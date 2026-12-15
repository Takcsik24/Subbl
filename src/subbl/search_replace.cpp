// Finding and replacing. See search_replace.h for where this comes from.

#include "search_replace.h"

#include "document.h"

#include "ass_dialogue.h"
#include "ass_file.h"

#include <libaegisub/exception.h>
#include <libaegisub/util.h>

#include <boost/locale/conversion.hpp>
#include <boost/regex/icu.hpp>

#include <functional>
#include <vector>

namespace subbl {

namespace {

const size_t bad_pos = size_t(-1);

/// Where a match sits in the field, and the expression that found it (Aegisub's MatchState).
struct MatchState {
	boost::u32regex *re = nullptr;
	size_t start = 0, end = bad_pos;

	explicit operator bool() const { return end != bad_pos; }
};

const MatchState bad_match{nullptr, 0, bad_pos};

auto FieldOf(SearchReplaceSettings::Field field) -> decltype(&AssDialogueBase::Text) {
	switch (field) {
	case SearchReplaceSettings::Field::Text: return &AssDialogueBase::Text;
	case SearchReplaceSettings::Field::Style: return &AssDialogueBase::Style;
	case SearchReplaceSettings::Field::Actor: return &AssDialogueBase::Actor;
	case SearchReplaceSettings::Field::Effect: return &AssDialogueBase::Effect;
	}
	throw agi::InternalError("Bad field for search");
}

std::string const &Normalized(AssDialogue const *diag, decltype(&AssDialogueBase::Text) field) {
	auto &value = const_cast<AssDialogue *>(diag)->*field;
	auto normalized = boost::locale::normalize(value.get());
	if (normalized != value) value = normalized;
	return value.get();
}

using Matcher = std::function<MatchState(AssDialogue const *, size_t)>;

class NoopAccessor {
	boost::flyweight<std::string> AssDialogueBase::*field;
	size_t start = 0;

public:
	explicit NoopAccessor(SearchReplaceSettings::Field f) : field(FieldOf(f)) {}

	std::string get(AssDialogue const *d, size_t s) {
		start = s;
		return Normalized(d, field).substr(s);
	}

	MatchState make_match_state(size_t s, size_t e, boost::u32regex *r = nullptr) {
		return {r, s + start, e + start};
	}
};

class SkipTagsAccessor {
	boost::flyweight<std::string> AssDialogueBase::*field;
	agi::util::tagless_find_helper helper;

public:
	explicit SkipTagsAccessor(SearchReplaceSettings::Field f) : field(FieldOf(f)) {}

	std::string get(AssDialogue const *d, size_t s) {
		return helper.strip_tags(Normalized(d, field), s);
	}

	MatchState make_match_state(size_t s, size_t e, boost::u32regex *r = nullptr) {
		helper.map_range(s, e);
		return {r, s, e};
	}
};

template <typename Accessor>
Matcher MakeMatcher(SearchReplaceSettings const &settings, Accessor &&a) {
	if (settings.use_regex) {
		int flags = boost::u32regex::perl;
		if (!settings.match_case) flags |= boost::u32regex::icase;

		auto regex = boost::make_u32regex(settings.find, flags);

		return [=](AssDialogue const *diag, size_t start) mutable -> MatchState {
			boost::smatch result;
			auto const &str = a.get(diag, start);
			if (!u32regex_search(str, result, regex,
			                     start > 0 ? boost::match_not_bol : boost::match_default))
				return bad_match;
			return a.make_match_state(result.position(), result.position() + result.length(), &regex);
		};
	}

	bool full_match_only = settings.exact_match;
	bool match_case = settings.match_case;
	std::string look_for = settings.find;

	if (!settings.match_case) look_for = boost::locale::fold_case(look_for);

	return [=](AssDialogue const *diag, size_t start) mutable -> MatchState {
		const auto str = a.get(diag, start);
		if (full_match_only && str.size() != look_for.size()) return bad_match;

		if (match_case) {
			const auto pos = str.find(look_for);
			return pos == std::string::npos ? bad_match
			                                : a.make_match_state(pos, pos + look_for.size());
		}

		const auto pos = agi::util::ifind(str, look_for);
		return pos.first == bad_pos ? bad_match : a.make_match_state(pos.first, pos.second);
	};
}

Matcher GetMatcher(SearchReplaceSettings const &settings) {
	if (settings.skip_tags) return MakeMatcher(settings, SkipTagsAccessor(settings.field));
	return MakeMatcher(settings, NoopAccessor(settings.field));
}

void ReplaceIn(AssDialogue *diag, MatchState &ms, SearchReplaceSettings const &settings) {
	auto &diag_field = diag->*FieldOf(settings.field);
	auto text = diag_field.get();

	std::string replacement = settings.replace_with;
	if (ms.re) {
		auto to_replace = text.substr(ms.start, ms.end - ms.start);
		replacement = u32regex_replace(to_replace, *ms.re, replacement, boost::format_first_only);
	}

	diag_field = text.substr(0, ms.start) + replacement + text.substr(ms.end);
	ms.end = ms.start + replacement.size();
}

/// The row after `row`, back to the first one past the last (Aegisub's circular_next).
int NextRow(int row, int count) { return count <= 0 ? 0 : (row + 1) % count; }

}

bool Matches(AssDialogue const &line, SearchReplaceSettings const &settings) {
	auto matcher = GetMatcher(settings);
	return bool(matcher(&line, 0));
}

void SearchReplaceEngine::Configure(SearchReplaceSettings const &settings) {
	settings_ = settings;
	configured_ = true;
}

bool SearchReplaceEngine::FindNext(Document &doc, Caret &caret) {
	return FindReplace(doc, caret, false);
}

bool SearchReplaceEngine::ReplaceNext(Document &doc, Caret &caret) {
	return FindReplace(doc, caret, true);
}

bool SearchReplaceEngine::FindReplace(Document &doc, Caret &caret, bool replace) {
	// Aegisub's SearchReplaceEngine::FindReplace, with its context swapped for the document and the
	// caret: the search starts at the caret, runs to the end of the file and round to where it began.
	if (!configured_ || settings_.find.empty()) return false;
	const int count = doc.LineCount();
	if (count == 0) return false;

	auto matches = GetMatcher(settings_);
	const bool in_text = settings_.field == SearchReplaceSettings::Field::Text;

	const int started_at = doc.ActiveRow() >= 0 ? doc.ActiveRow() : 0;
	int row = started_at;
	AssDialogue *line = doc.Line(row);
	if (!line) return false;
	size_t pos = 0;

	MatchState replace_ms = bad_match;
	if (replace) {
		if (in_text) pos = caret.start;

		if ((replace_ms = matches(line, pos))) {
			size_t end = bad_pos;
			if (in_text) end = caret.end;

			if (end == bad_pos || (pos == replace_ms.start && end == replace_ms.end)) {
				doc.Edit();
				ReplaceIn(line, replace_ms, settings_);
				pos = replace_ms.end;
				doc.Commit("replace", DocumentChange::Kind::LineText, {row});
			} else {
				// The line matches, but the match was not the one on screen yet, so it is shown
				// rather than replaced.
				caret = {replace_ms.start, replace_ms.end};
				return true;
			}
		}
	} else if (in_text) {
		// on from the end of what is selected, or the same match would come back every time
		pos = caret.end;
	} else {
		// other fields match a whole line at a time, so the next line is where to look
		row = NextRow(row, count);
	}

	const std::vector<int> selected = doc.Selection();
	const bool selection_only =
	    selected.size() > 1 && settings_.limit_to == SearchReplaceSettings::Limit::Selected;

	for (;;) {
		AssDialogue *at = doc.Line(row);
		const bool skip = !at ||
		                  (selection_only &&
		                   std::find(selected.begin(), selected.end(), row) == selected.end()) ||
		                  (settings_.ignore_comments && at->Comment);
		if (!skip) {
			if (MatchState ms = matches(at, pos)) {
				if (selection_only) doc.SetSelection(selected, row);   // keep the selection as it is
				else doc.SetSelection({row}, row);
				if (in_text) caret = {ms.start, ms.end};
				return true;
			}
		}
		pos = 0;
		row = NextRow(row, count);
		if (doc.Line(row) == line) break;
	}

	// Something was replaced and there is no other match: the new text is what the caret covers.
	if (replace_ms && in_text) caret = {replace_ms.start, replace_ms.end};
	return bool(replace_ms);
}

int SearchReplaceEngine::ReplaceAll(Document &doc) {
	if (!configured_ || settings_.find.empty()) return 0;

	int count = 0;
	auto matches = GetMatcher(settings_);

	const std::vector<int> selected = doc.Selection();
	const bool selection_only = settings_.limit_to == SearchReplaceSettings::Limit::Selected;

	std::vector<int> touched;
	AssFile &ass = doc.Edit();
	int row = -1;
	for (auto &diag : ass.Events) {
		++row;
		if (selection_only && std::find(selected.begin(), selected.end(), row) == selected.end())
			continue;
		if (settings_.ignore_comments && diag.Comment) continue;

		const int before = count;
		if (settings_.use_regex) {
			if (MatchState ms = matches(&diag, 0)) {
				auto &diag_field = diag.*FieldOf(settings_.field);
				std::string const &text = diag_field.get();
				count += int(std::distance(
				    boost::u32regex_iterator<std::string::const_iterator>(begin(text), end(text), *ms.re),
				    boost::u32regex_iterator<std::string::const_iterator>()));
				diag_field = u32regex_replace(text, *ms.re, settings_.replace_with);
			}
		} else {
			size_t pos = 0;
			while (MatchState ms = matches(&diag, pos)) {
				++count;
				ReplaceIn(&diag, ms, settings_);
				pos = ms.end;
			}
		}
		if (count != before) touched.push_back(row);
	}

	if (count > 0) doc.Commit("replace", DocumentChange::Kind::LineText, touched);
	return count;
}

}
