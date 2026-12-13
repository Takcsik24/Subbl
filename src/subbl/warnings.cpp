#include "warnings.h"

#include "bubble.h"
#include "document.h"
#include "tag_scan.h"

#include "ass_dialogue.h"
#include "ass_file.h"

#include <algorithm>
#include <map>

namespace subbl {

namespace {

/// The tags that need a clock to mean anything, longest name first so `\fade` is not read as `\fad`.
const char *const kAnimated[] = { "fade", "fad", "move", "t" };
/// Karaoke, which needs a clock and audio both.
const char *const kKaraoke[] = { "kf", "ko", "kt", "k", "K" };

/// Walks the override blocks of `text`, handing every tag to `visit(name_start, tag_start, tag_end)`.
template <typename Visit>
void ForEachTag(std::string const& text, Visit visit) {
	size_t i = 0;
	while (i < text.size()) {
		if (text[i] != '{') { ++i; continue; }
		const size_t close = text.find('}', i);
		if (close == std::string::npos) break;
		for (size_t j = i + 1; j < close; ) {
			if (text[j] != '\\') { ++j; continue; }
			const size_t end = TagEnd(text, j + 1, close);
			visit(j + 1, j, end);
			j = end;
		}
		i = close + 1;
	}
}

/// The name of the animated or karaoke tag starting at `at`, or nullptr.
const char *TimedTagAt(std::string const& text, size_t at) {
	for (const char *name : kAnimated)
		if (TagIs(text, at, name)) return name;
	for (const char *name : kKaraoke)
		if (TagIs(text, at, name)) return name;
	return nullptr;
}

bool IsKaraoke(std::string const& name) {
	for (const char *known : kKaraoke)
		if (name == known) return true;
	return false;
}

/// The parameters of a bracketed tag, split at the commas outside any brackets.
std::vector<std::string> Parameters(std::string const& text, size_t from, size_t to) {
	std::vector<std::string> out;
	const size_t open = text.find('(', from);
	if (open == std::string::npos || open >= to) return out;
	size_t depth = 0, start = open + 1;
	for (size_t i = open; i < to; ++i) {
		if (text[i] == '(') { ++depth; if (depth == 1) start = i + 1; continue; }
		if (text[i] == ')') {
			if (--depth == 0) { out.push_back(text.substr(start, i - start)); break; }
			continue;
		}
		if (text[i] == ',' && depth == 1) {
			out.push_back(text.substr(start, i - start));
			start = i + 1;
		}
	}
	for (auto &value : out) {
		const size_t first = value.find_first_not_of(" \t");
		const size_t last = value.find_last_not_of(" \t");
		value = first == std::string::npos ? std::string() : value.substr(first, last - first + 1);
	}
	return out;
}

}

const char *WarningText(WarningKind kind) {
	switch (kind) {
	case WarningKind::AnimatedTags:      return "Animated tags, which a page has no time to animate over";
	case WarningKind::KaraokeTags:       return "Karaoke tags, which need a time and a sound";
	case WarningKind::FitFailed:         return "The text does not fit its bubble";
	case WarningKind::BubbleWithoutText: return "The bubble has no text line";
	case WarningKind::TextWithoutBubble: return "The text line has no bubble";
	case WarningKind::DuplicateSerial:   return "Two lines carry this number";
	}
	return "";
}

std::vector<std::string> AnimatedTagsIn(std::string const& text) {
	std::vector<std::string> found;
	ForEachTag(text, [&](size_t name_at, size_t, size_t) {
		if (const char *name = TimedTagAt(text, name_at)) {
			const std::string tag = std::string("\\") + name;
			if (std::find(found.begin(), found.end(), tag) == found.end()) found.push_back(tag);
		}
	});
	return found;
}

std::string WithoutAnimatedTags(std::string const& text) {
	std::string out;
	size_t i = 0;
	while (i < text.size()) {
		if (text[i] != '{') { out += text[i++]; continue; }
		const size_t close = text.find('}', i);
		if (close == std::string::npos) { out.append(text, i, std::string::npos); break; }

		std::string block;
		size_t j = i + 1;
		while (j < close) {
			if (text[j] != '\\') { block += text[j++]; continue; }
			const size_t end = TagEnd(text, j + 1, close);
			const char *name = TimedTagAt(text, j + 1);
			if (!name) block.append(text, j, end - j);
			else if (std::string(name) == "move") {
				// the line stays where the movement began
				const auto params = Parameters(text, j + 1, end);
				if (params.size() >= 2) block += "\\pos(" + params[0] + "," + params[1] + ")";
			}
			j = end;
		}
		if (!block.empty()) { out += '{'; out += block; out += '}'; }
		i = close + 1;
	}
	return out;
}

std::vector<LineWarning> CheckLines(Document const& doc, std::vector<int> const& fit_failed) {
	// the serial numbers first: which ones exist, how often, and whether both halves are there
	std::map<int, int> bubbles, texts;             // number -> how many lines carry it
	for (int row = 0, count = doc.LineCount(); row < count; ++row) {
		AssDialogue const *line = doc.Line(row);
		if (!line || line->Comment) continue;   // a commented line is not drawn, so it is not warned about
		if (const auto serial = ParseSerial(line->Effect.get()))
			++(serial->kind == SerialKind::Bubble ? bubbles : texts)[serial->number];
	}

	std::vector<LineWarning> warnings;
	for (int row = 0, count = doc.LineCount(); row < count; ++row) {
		AssDialogue const *line = doc.Line(row);
		if (!line || line->Comment) continue;

		LineWarning warning;
		warning.row = row;
		warning.tags = AnimatedTagsIn(line->Text.get());
		const bool karaoke = std::any_of(warning.tags.begin(), warning.tags.end(),
		                                 [](std::string const& t) { return IsKaraoke(t.substr(1)); });
		const bool animated = std::any_of(warning.tags.begin(), warning.tags.end(),
		                                  [](std::string const& t) { return !IsKaraoke(t.substr(1)); });
		if (animated) warning.kinds.push_back(WarningKind::AnimatedTags);
		if (karaoke) warning.kinds.push_back(WarningKind::KaraokeTags);
		if (std::find(fit_failed.begin(), fit_failed.end(), row) != fit_failed.end())
			warning.kinds.push_back(WarningKind::FitFailed);

		if (const auto serial = ParseSerial(line->Effect.get())) {
			const auto &same = serial->kind == SerialKind::Bubble ? bubbles : texts;
			const auto &other = serial->kind == SerialKind::Bubble ? texts : bubbles;
			if (serial->kind == SerialKind::Bubble && !other.count(serial->number))
				warning.kinds.push_back(WarningKind::BubbleWithoutText);
			if (serial->kind == SerialKind::Text && !other.count(serial->number))
				warning.kinds.push_back(WarningKind::TextWithoutBubble);
			const auto found = same.find(serial->number);
			if (found != same.end() && found->second > 1)
				warning.kinds.push_back(WarningKind::DuplicateSerial);
		}

		if (warning.kinds.empty()) continue;
		if (const auto page = doc.PageOfLine(row)) warning.page = int(*page) + 1;
		warnings.push_back(std::move(warning));
	}
	return warnings;
}

int RemoveAnimatedTags(Document& doc, std::vector<int> const& rows, std::string const& description) {
	std::vector<std::pair<int, std::string>> changes;
	for (int row : rows) {
		AssDialogue const *line = doc.Line(row);
		if (!line || line->Comment) continue;   // commented lines are not warned about either
		std::string text = WithoutAnimatedTags(line->Text.get());
		if (text != line->Text.get()) changes.emplace_back(row, std::move(text));
	}
	if (changes.empty()) return 0;

	doc.Edit();
	std::vector<int> touched;
	for (auto const& change : changes) {
		if (AssDialogue *line = doc.Line(change.first)) {
			line->Text = change.second;
			touched.push_back(change.first);
		}
	}
	doc.Commit(description, DocumentChange::Kind::LineText, touched);
	return int(touched.size());
}

}
