// Subbl core: finding and replacing text in the lines (wx-free).
//
// Ported from Aegisub's `search_replace_engine.{h,cpp}`. The matching is kept exactly as Aegisub
// does it, down to the ICU regular expressions and the tag-skipping accessor; what is replaced is
// the way it reaches the editor: Aegisub walks through its context and its two selection
// controllers, while here the document is handed in and the caret of the edit box comes and goes as
// a pair of offsets, so the core can be tested without a window.
#pragma once

#include <cstddef>
#include <string>

class AssDialogue;

namespace subbl {

class Document;

struct SearchReplaceSettings {
	enum class Field {
		Text = 0,
		Style,
		Actor,
		Effect,
	};

	enum class Limit {
		All = 0,
		Selected,
	};

	std::string find;
	std::string replace_with;

	Field field = Field::Text;
	Limit limit_to = Limit::All;

	bool match_case = false;
	bool use_regex = false;
	bool ignore_comments = false;
	bool skip_tags = false;
	bool exact_match = false;
};

/// Does this line match? The lines Select Lines picks are the lines this says yes to.
bool Matches(AssDialogue const &line, SearchReplaceSettings const &settings);

/// Finding and replacing over a document, keeping Aegisub's own order of search: on from the caret,
/// through the file and round to the line it started on.
class SearchReplaceEngine {
public:
	/// What the edit box's caret covers, where a search carries on from and where it is put back.
	struct Caret {
		size_t start = 0;
		size_t end = 0;
	};

	void Configure(SearchReplaceSettings const &settings);
	bool Configured() const { return configured_; }
	SearchReplaceSettings const &Settings() const { return settings_; }

	/// Aegisub's FindNext: the next match from the caret, which becomes the selected line and the
	/// caret's new place. False when nothing in the file matches.
	bool FindNext(Document &doc, Caret &caret);
	/// Aegisub's ReplaceNext: replace the match the caret is already on, then find the next.
	bool ReplaceNext(Document &doc, Caret &caret);
	/// Every match, in one undo step. Returns how many were replaced.
	int ReplaceAll(Document &doc);

private:
	bool FindReplace(Document &doc, Caret &caret, bool replace);

	SearchReplaceSettings settings_;
	bool configured_ = false;
};

}
