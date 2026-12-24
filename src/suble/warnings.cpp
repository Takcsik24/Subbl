#include "warnings.h"

#include "bubble.h"
#include "bubble_lines.h"
#include "document.h"
#include "tag_scan.h"
#include "text_measure.h"

#include "ass_dialogue.h"
#include "ass_file.h"

#include <algorithm>
#include <map>

namespace suble {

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
	case WarningKind::DoesNotFit:        return "The text does not fit its bubble";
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

FitCheck::FitCheck(std::string const& script) : measure_(std::make_unique<TextMeasure>(script)) { }
FitCheck::~FitCheck() = default;

bool FitCheck::Overflows(std::string const& style, std::string const& text, ShapeRect const& area) {
	if (area.width <= 0 || area.height <= 0) return false;
	const std::string key = style + '\n' + text + '\n' +
	                        std::to_string(int(area.width * 16)) + 'x' + std::to_string(int(area.height * 16));
	const auto known = known_.find(key);
	if (known != known_.end()) return known->second;

	// typing fills this up a line at a time; it is only a cache, so it can start over
	if (known_.size() > 4096) known_.clear();
	const auto size = measure_->Measure(style, text);
	// nothing drawn is nothing to spill out
	const bool over = size.ok && (size.clipped || size.width > area.width || size.height > area.height);
	known_[key] = over;
	return over;
}

std::vector<LineWarning> CheckLines(Document const& doc, FitCheck *fit) {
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
		if (const auto serial = ParseSerial(line->Effect.get())) {
			const auto &same = serial->kind == SerialKind::Bubble ? bubbles : texts;
			const auto &other = serial->kind == SerialKind::Bubble ? texts : bubbles;
			if (serial->kind == SerialKind::Bubble && !other.count(serial->number))
				warning.kinds.push_back(WarningKind::BubbleWithoutText);
			if (serial->kind == SerialKind::Text && !other.count(serial->number))
				warning.kinds.push_back(WarningKind::TextWithoutBubble);
			const auto found = same.find(serial->number);
			// A bubble of more than one box has a text line in each, so that many text lines of one
			// number are what it should have; two bubbles of a number are always two too many.
			size_t allowed = 1;
			if (serial->kind == SerialKind::Text) {
				const auto owners = RowsOfSerial(doc.Ass(), {SerialKind::Bubble, serial->number});
				AssDialogue const *owner = owners.empty() ? nullptr : doc.Line(owners.front());
				const auto owner_box = owner ? ReadBubble(*owner) : std::nullopt;
				if (owner_box) allowed = owner_box->TextAreaCount();
			}
			if (found != same.end() && found->second > allowed)
				warning.kinds.push_back(WarningKind::DuplicateSerial);

			// the text of a bubble is measured against the room the bubble gives it
			if (fit && serial->kind == SerialKind::Text) {
				const auto bubbles = RowsOfSerial(doc.Ass(), {SerialKind::Bubble, serial->number});
				AssDialogue const *bubble = bubbles.empty() ? nullptr : doc.Line(bubbles.front());
				const auto box = bubble ? ReadBubble(*bubble) : std::nullopt;
				const auto texts = RowsOfSerial(doc.Ass(), {SerialKind::Text, serial->number});
				const auto which = std::find(texts.begin(), texts.end(), row);
				const size_t index = which == texts.end() ? 0 : size_t(which - texts.begin());
				if (box && fit->Overflows(line->Style, line->Text.get(), box->TextArea(index)))
					warning.kinds.push_back(WarningKind::DoesNotFit);
			}
		}

		if (warning.kinds.empty()) continue;
		std::sort(warning.kinds.begin(), warning.kinds.end());   // the order of the enum, as promised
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
