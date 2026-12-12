// Subbl core: bubble serial numbers (wx-free)
#pragma once

#include "shapes.h"

#include <optional>
#include <string>
#include <vector>

class AssDialogue;
class AssFile;

namespace subbl {

enum class SerialKind { Bubble, Text };

struct Serial {
	SerialKind kind;
	int number;
};

/// Parse an Effect field such as "bubble 12" or "text 12". Anything else gives nullopt.
std::optional<Serial> ParseSerial(std::string const& effect);

/// Format a serial back into an Effect field ("bubble N" / "text N").
std::string FormatSerial(Serial serial);

/// The next free number: highest serial in the file plus one (1 for an empty file).
/// Numbers are never reused automatically, so deleting a bubble leaves a gap.
int NextSerial(AssFile const& ass);

/// Renumber bubbles and their text lines together as 1..N, keeping the current order.
/// Returns the number of distinct bubbles after renumbering.
int Renumber(AssFile &ass);

// ---- Bubble lines (requirements section 9) ----

/// Where a bubble sits on its page, in page pixels. A bubble is drawn from its top-left corner (\an7).
struct BubbleBox {
	double x = 0, y = 0;
	double width = 0, height = 0;
	Shape const *shape = nullptr;   ///< null for a drawing Subbl did not make: then the whole box is text area

	/// The rectangle the text may use, in page pixels.
	ShapeRect TextArea() const;
};

/// A new bubble's line: layer 0, \an7 at its corner, the shape drawn in white with a black outline,
/// sized with \fscx and \fscy so the Scale tool can resize it.
std::string BubbleLineText(Shape const &shape, BubbleBox const &box);
/// The line that goes with a bubble: \an5 in the middle of the bubble's text area.
std::string BubbleTextLineText(BubbleBox const &box);
/// The size a new bubble gets on a page of this size: a quarter of its width, three units wide to two high.
BubbleBox DefaultBubbleBox(int page_width, int page_height);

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
