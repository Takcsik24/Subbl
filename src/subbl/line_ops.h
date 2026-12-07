// Subbl core: line operations of the Edit and Subtitle menus (wx-free). Each follows the Aegisub command of the
// same name (src/command/edit.cpp, grid.cpp) and works on the Document's selection.
#pragma once

#include <array>
#include <string>

namespace subbl {

class Document;

/// "Copy Lines": the selected lines' ASS "Dialogue:" text in file order, joined by CRLF (empty when none selected).
std::string CopyLines(Document const& doc);
/// "Cut Lines": the same text; the lines are then deleted (one undo step).
std::string CutLines(Document &doc);
/// "Paste Lines": every clipboard line is inserted before the active line (a line that is not "Dialogue:" ASS becomes
/// a line with only that text, on the page of the active line). The pasted lines are selected, the first is active.
/// Returns false when nothing was pasted.
bool PasteLines(Document &doc, std::string const& clipboard);
/// The text-box variant: pastes only when the clipboard is ASS "Dialogue:" lines (all of them valid); false otherwise.
bool PasteDialogueLines(Document &doc, std::string const& clipboard);

/// The fields of "Paste Lines Over", in Aegisub's order.
/// Subbl: Aegisub's Start Time and End Time (which are hidden page slots here) are one field, the page number.
enum PasteOverField { kComment, kLayer, kPage, kStyle, kActor, kMarginL, kMarginR, kMarginV, kEffect, kText, kPasteOverFieldCount };
using PasteOverFields = std::array<bool, kPasteOverFieldCount>;
/// "Paste Lines Over": the clipboard lines replace the chosen fields of the selected lines (of the lines from the
/// active one downwards when fewer than two are selected). Returns false when nothing changed.
bool PasteOver(Document &doc, std::string const& clipboard, PasteOverFields const& fields);

/// "Duplicate Lines": each contiguous block of selected lines is copied right after the block; the copies are selected.
bool DuplicateLines(Document &doc);
/// "Join Lines > Concatenate": the text of the selected lines (two or more) joins the first one with spaces, its end
/// becomes the latest end, the other lines are removed.
bool JoinConcatenate(Document &doc);
/// "Swap Lines": exactly two selected lines trade places.
bool SwapLines(Document &doc);

}
