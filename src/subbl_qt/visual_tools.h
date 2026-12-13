// Aegisub's visual typesetting tools over Subbl's pages (requirements section 7).
//
// Aegisub's Standard tool sets the position on a double-click; in Subbl that double-click adds a
// bubble, and positioning by double-click is the Drag tool's, which Aegisub gives it too.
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
		Standard,   ///< Aegisub's cross; in Subbl a double-click adds a bubble instead of positioning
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

	/// A double-click in the Drag tool, as Aegisub's VisualToolDrag::OnDoubleClick: every selected line
	/// moves by the step that puts the active line under the mouse.
	bool DoubleClick(size_t page, QPointF point);

	/// What the screen should draw over a page, in script coordinates.
	struct Marks {
		std::vector<QPointF> handles;        ///< one per line that can be dragged on this page
		std::vector<bool> selected;          ///< which of them belong to selected lines
		size_t active_handle = size_t(-1);   ///< which of them is the line being dragged
		std::optional<QPointF> scale_at;     ///< where the scale guides go
		double scale_x = 0, scale_y = 0;     ///< the active line's \fscx and \fscy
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
