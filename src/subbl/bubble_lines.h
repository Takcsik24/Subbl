// Subbl core: the bubble lines themselves (wx-free). Requirements section 9.
//
// Kept apart from bubble.h, which holds the serial numbers alone: the wx Aegisub target compiles that
// one for its TXT export and has neither the shapes nor the Document.
#pragma once

#include "bubble.h"
#include "shapes.h"

#include <optional>
#include <string>
#include <vector>

class AssDialogue;
class AssFile;

namespace subbl {

/// Where a bubble sits on its page, in page pixels. A bubble is drawn from its top-left corner (\an7).
struct BubbleBox {
	double x = 0, y = 0;
	double width = 0, height = 0;
	Shape const *shape = nullptr;   ///< null for a drawing Subbl did not make: then the whole box is text area

	/// The rectangle the text may use, in page pixels.
	/// Where one of its text lines goes, in page pixels. A shape of more than one box has an area for
	/// each; `index` past the last gives the last.
	ShapeRect TextArea(size_t index = 0) const;
	/// How many text lines this bubble holds: one for each of its shape's boxes.
	size_t TextAreaCount() const;
};

/// A new bubble's line: layer 0, \an7 at its corner, the shape drawn in white with a black outline,
/// sized with \fscx and \fscy so the Scale tool can resize it.
std::string BubbleLineText(Shape const &shape, BubbleBox const &box);
/// The line that goes with a bubble: \an5 in the middle of the bubble's text area.
std::string BubbleTextLineText(BubbleBox const &box, size_t index = 0);
/// The size a new bubble gets on a page of this size: a quarter of its width, three units wide to two high.
/// A new bubble of that shape in the middle of the page: a rectangle a quarter of the page wide
/// and two thirds as tall, and the other shapes beside it as their own scales say.
BubbleBox DefaultBubbleBox(int page_width, int page_height, Shape const *shape = nullptr);

/// The page in the coordinates \pos and \fscx are written in. The renderer keeps the script's own
/// PlayResX (384 when it has none) and fits it to the page, so a tag's units are not page pixels:
/// page pixels times `ScriptUnitsPerPixel` are script units.
ShapeRect ScriptPage(AssFile const &ass, int page_width, int page_height);
double ScriptUnitsPerPixel(AssFile const &ass, int page_width);

/// Read a bubble line back. Nothing when the line holds no drawing.
std::optional<BubbleBox> ReadBubble(AssDialogue const &line);
/// Move a line's \pos by (dx, dy). Returns false when it has no \pos.
bool MoveLine(AssDialogue &line, double dx, double dy);

/// The rows of the lines carrying this serial, in file order (normally one; more means a duplicate).
std::vector<int> RowsOfSerial(AssFile const &ass, Serial serial);

class Document;

/// Add a bubble of this shape on `page`, after the page's last line, with the next free serial.
/// It becomes the selected line. One undo step; returns its row.
int AddBubble(Document &doc, Shape const &shape, size_t page, BubbleBox const &box);

/// The text line of the bubble on `row`: the row it is already on, or a new line right after the
/// bubble (layer one higher, centred in the bubble's text area) as one undo step. Either way that line
/// becomes the selected one. Returns -1 when `row` is not a bubble.
int AddTextForBubble(Document &doc, int row);


}
