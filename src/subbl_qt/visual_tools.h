// Aegisub's visual typesetting tools over Subbl's pages (requirements section 7).
//
// Aegisub has one Standard tool whose double-click sets the position; Subbl's Standard adds bubbles
// instead, so Aegisub's behaviour lives in a Position tool of its own, with Aegisub's A shortcut.
//
// Everything here works in script coordinates, the ones \pos and \fscx are written in, except the
// scale drag, which follows the mouse across the screen as Aegisub's does.
#pragma once

#include <QPointF>
#include <QRectF>

#include <functional>
#include <optional>
#include <string>
#include <vector>

class AssDialogue;

namespace subbl { class Document; }

namespace subbl_qt {

class VisualTools {
public:
	enum class Tool {
		Standard,   ///< Subbl's own: a double-click adds a bubble
		Position,   ///< Aegisub's cross: a double-click sets \pos
		Drag,       ///< Aegisub's drag: move a line, and a bubble's text with it
		Scale,      ///< Aegisub's scale: \fscx and \fscy follow the mouse
	};

	explicit VisualTools(subbl::Document &doc) : doc_(doc) {}

	void SetTool(Tool tool);
	Tool CurrentTool() const { return tool_; }

	/// A press on a page. `point` is in script coordinates, `view` in screen pixels.
	/// Returns true when the tool took the press (so the screen should not pan or select).
	bool Press(size_t page, QPointF point, QPointF view);
	/// The mouse moved while held.
	void Move(QPointF point, QPointF view);
	/// The button came up: the next drag starts a new undo step.
	void Release();
	bool Dragging() const { return dragging_; }

	/// A double-click in the Position tool: put the active line where it was clicked.
	bool SetPosition(size_t page, QPointF point);

	/// What the screen should draw over a page, in script coordinates.
	struct Marks {
		std::vector<QPointF> handles;    ///< one per line that can be dragged on this page
		std::optional<QRectF> frame;     ///< the active line's box, when it is a bubble
	};
	Marks MarksFor(size_t page) const;

	/// Moving a bubble moves its text line with it (requirements section 9).
	bool linked_move = true;

private:
	/// The topmost line on `page` whose position is within reach of `point`, or -1.
	int LineAt(size_t page, QPointF point) const;
	/// Where a line sits, in script coordinates, and the box of a bubble.
	std::optional<QPointF> PositionOf(AssDialogue const &line) const;
	void MoveRows(QPointF delta);
	std::string CoalesceId() const;

	subbl::Document &doc_;
	Tool tool_ = Tool::Standard;
	bool dragging_ = false;
	int row_ = -1;              ///< the line being dragged
	QPointF grab_;              ///< where inside the line the drag started, in script coordinates
	QPointF start_view_;        ///< where the scale drag started, in screen pixels
	double start_scale_x_ = 100, start_scale_y_ = 100;
	long long drag_ = 0;        ///< counts the drags, so each one is an undo step of its own
};

}
