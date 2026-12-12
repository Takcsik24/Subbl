// Override tags at the cursor, ported from Aegisub's src/command/edit.cpp (parsed_line, normalize_pos,
// update_lines, toggle_override_tag) with the wx parts left to the caller.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <libaegisub/color.h>

class AssDialogue;
class AssDialogueBlock;
class AssOverrideTag;
class AssStyle;

namespace subbl {

class Document;

/// One line with its tags parsed out (Aegisub's parsed_line).
struct ParsedLine {
	AssDialogue *line = nullptr;
	std::vector<std::unique_ptr<AssDialogueBlock>> blocks;

	explicit ParsedLine(AssDialogue *line);
	ParsedLine(ParsedLine &&) = default;
	ParsedLine &operator=(ParsedLine &&) = default;
	~ParsedLine();

	/// The last tag of this name (or its alternative) in or before block `blockn`, or nullptr.
	AssOverrideTag const *FindTag(int blockn, std::string const &name, std::string const &alt = "") const;
	/// Which block the plain-text position `pos` is in.
	int BlockAtPos(int pos) const;
	/// Insert or change a tag, returning how far the text after `orig_pos` moved.
	int SetTag(std::string const &tag, std::string const &value, int norm_pos, int orig_pos);

	/// What the tag says at that block, or `initial` when it is not set there.
	int GetInt(int blockn, int initial, std::string const &name, std::string const &alt = "") const;
	bool GetBool(int blockn, bool initial, std::string const &name, std::string const &alt = "") const;
	double GetDouble(int blockn, double initial, std::string const &name, std::string const &alt = "") const;
	std::string GetString(int blockn, std::string const &initial, std::string const &name,
	                      std::string const &alt = "") const;
	agi::Color GetColor(int blockn, agi::Color initial, std::string const &name,
	                    std::string const &alt = "") const;
};

/// The position in the line's plain text that the position `pos` in the text with tags stands at.
int NormalizePos(std::string const &text, int pos);

/// Aegisub's update_lines: run `change` on every selected line and commit the lot under one description.
/// Returns how far the active line's text moved, so the caller can shift the text cursor.
int UpdateLines(Document &doc, std::string const &description, int sel_start, int sel_end,
                std::function<int(AssDialogue *line, int sel_start, int sel_end, int norm_sel_start,
                                  int norm_sel_end)> const &change);

/// Aegisub's toggle_override_tag: \b, \i, \u or \s on or off from where the style leaves it.
/// `field` is the matching AssStyle member. Returns the shift for the text cursor.
int ToggleOverrideTag(Document &doc, bool AssStyle::*field, std::string const &tag,
                      std::string const &description, int sel_start, int sel_end);

/// The style a line uses, or a default style when it names one the script has not got.
AssStyle StyleOfLine(Document const &doc, AssDialogue const *line);

}
