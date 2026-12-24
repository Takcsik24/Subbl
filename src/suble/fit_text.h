// Suble core: fit a bubble's text inside the bubble (wx-free). Requirements section 10.
//
// Fitting breaks a line where it is too wide and, only when breaking is not enough, shrinks the font.
// A line with room to spare grows again, but never past the size its style gives it, so deleting a
// word puts back the size an earlier fit took away without a short line ever swelling to fill its
// bubble. The text the user typed is kept as far as possible — their own `\N` breaks stay, and so does
// every tag; the font size tags are the only ones rewritten, plus a drawing's `\fscx` and `\fscy`,
// which carry the same ratio so a drawing shrinks with the text around it.
#pragma once

#include "shapes.h"

#include <string>
#include <vector>

namespace suble {

class Document;
class TextMeasure;

struct FitOptions {
	/// A line is left alone rather than shrunk below this font size, in script units.
	double min_font_size = 8;
	/// How the font size is rounded on the way down, in script units.
	double size_step = 0.5;
};

enum class FitOutcome {
	AlreadyFits,   ///< it fitted as it was: nothing changed
	Fitted,        ///< broken and/or shrunk to fit
	TooSmall,      ///< it cannot fit without going under the minimum font size: nothing changed
	NothingToFit,  ///< no text to measure, or no room to put it in
};

struct FitResult {
	FitOutcome outcome = FitOutcome::NothingToFit;
	std::string text;     ///< the line's new text (the old one unless the outcome is Fitted)
	double ratio = 1;     ///< what the font size was multiplied by
	double font_size = 0; ///< the size the line's own text ended up at
};

/// Break and shrink `text` until its ink sits inside `area` (script units, as `\pos` and `\fs` are).
/// Breaks go at the line-break opportunities of the text's own script (ICU's rules), so text without
/// spaces, Japanese and Chinese for one, breaks between characters. No break is put next to a `\h` or
/// `\n` escape, so those still hold words together.
FitResult FitTextToArea(TextMeasure &measure, std::string const& style, std::string const& text,
                        ShapeRect const& area, FitOptions const& options = {});

/// The rows of every text line of a bubble, in file order.
std::vector<int> TextLineRows(Document const& doc);

/// Fit the text lines on `rows` into their own bubbles' text areas, as one undo step called
/// `description`. Rows that are not a bubble's text line, or whose bubble is gone, are left alone.
/// The rows that would need a font size under the minimum are added to `too_small` when it is given.
/// Returns how many lines changed; nothing is committed when that is zero.
int FitTextLines(Document &doc, std::vector<int> const& rows, FitOptions const& options,
                 std::string const& description, std::vector<int> *too_small = nullptr);

}
