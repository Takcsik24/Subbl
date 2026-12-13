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
		RotateZ,    ///< Aegisub's rotate Z: the ring turns \frz about \org
		RotateXY,   ///< Aegisub's rotate X/Y: the grid turns \frx and \fry
		Scale,      ///< Aegisub's scale: \fscx and \fscy follow the mouse
		Clip,       ///< Aegisub's clip: a rectangle \clip, with the rest of the page shaded
		VectorClip, ///< Aegisub's vector clip: the drawing of a \clip
	};

	/// The four Colour/Visual Tools options Aegisub draws its tools with, and plain black for shading.
	enum class Ink { LinesPrimary, LinesSecondary, HighlightPrimary, HighlightSecondary, Black };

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

	/// One piece of what a tool draws, in script coordinates. Sizes that Aegisub keeps the same on
	/// screen whatever the zoom (a feature, the scale guides) are in screen pixels instead, as noted.
	struct Shape {
		enum class Kind {
			Line,       ///< `points` from end to end
			Polyline,   ///< `points` in order, not closed
			Polygon,    ///< `points` in order, closed and filled
			Rect,       ///< the rectangle between points[0] and points[1]
			Ring,       ///< at points[0], between `inner` and `radius` (screen pixels), `span` degrees
			Circle,     ///< at points[0], `radius` screen pixels across
			Shade,      ///< the page outside (or, inverted, inside) the polygons in `points`/`counts`
		};
		Kind kind = Kind::Line;
		std::vector<QPointF> points;
		std::vector<int> counts;      ///< Shade: how many points each polygon has
		double radius = 0, inner = 0; ///< Ring and Circle, in screen pixels
		double from_angle = 0, span = 360;   ///< Ring, degrees anticlockwise from the x axis
		Ink pen = Ink::LinesSecondary;
		Ink fill = Ink::HighlightPrimary;
		double fill_alpha = 0;        ///< 0 draws no fill
		double pen_width = 1;         ///< 0 draws no outline
		double pen_alpha = 1;
		bool dashed = false;
		bool inverted = false;        ///< Shade: shade what is inside the polygons instead of outside
	};

	/// What the screen should draw over a page, in script coordinates.
	struct Marks {
		std::vector<Shape> shapes;           ///< what the rotation, clip and vector clip tools draw
		std::vector<QPointF> triangles;      ///< Aegisub's DRAG_BIG_TRIANGLE features (the \org point)
		std::vector<QPointF> handles;        ///< one per line that can be dragged on this page
		std::vector<bool> selected;          ///< which of them belong to selected lines
		size_t active_handle = size_t(-1);   ///< which of them is the line being dragged
		std::optional<QPointF> scale_at;     ///< where the scale guides go
		double scale_x = 0, scale_y = 0;     ///< the active line's \fscx and \fscy
	};
	Marks MarksFor(size_t page) const;

	/// Moving a bubble moves its text line with it (requirements section 9).
	bool linked_move = true;
	/// How many screen pixels a script unit is, so the parts Aegisub keeps a fixed size on screen
	/// (a ring's smallest radius, the grid) can be worked out in script units.
	void SetViewScale(double scale) { view_scale_ = scale > 0 ? scale : 1; }
	/// The page the tools draw on: the active line's, so a tool follows the selection.
	std::optional<size_t> ActivePage() const;
	/// Ctrl snaps rotations to 30 degrees and shift holds one axis, as in Aegisub.
	void SetModifiers(bool ctrl, bool shift) { ctrl_ = ctrl; shift_ = shift; }

private:
	/// The topmost line on `page` whose position is within reach of `point`, or -1.
	int LineAt(size_t page, QPointF point) const;
	/// Where a line sits, in script coordinates, and the box of a bubble.
	std::optional<QPointF> PositionOf(AssDialogue const &line) const;
	/// What a line's own tags say, as Aegisub's GetLine... helpers read them.
	std::optional<QPointF> OriginOf(AssDialogue const &line) const;
	QPointF RotationXYOf(AssDialogue const &line) const;
	double RotationZOf(AssDialogue const &line) const;
	QRectF ClipOf(AssDialogue const &line, bool &inverse) const;
	/// The page the tools draw on, in script units.
	QPointF PageSize() const;
	/// Write a tag on every selected line, as Aegisub's SetSelectedOverride does. One undo step a drag.
	void SetSelectedTag(std::string const &tag, std::string const &value);
	/// Where the rotation tools turn about: the line's \org, or its position.
	QPointF PivotOf(AssDialogue const &line) const;
	/// Write the clip rectangle from `clip_start_` to this point onto the selected lines.
	void SetClip(QPointF point);
	/// The shapes the rotation and clip tools draw for the active line.
	void AddRotateZShapes(Marks &marks, AssDialogue const &line) const;
	void AddRotateXYShapes(Marks &marks, AssDialogue const &line) const;
	void AddClipShapes(Marks &marks, AssDialogue const &line) const;
	void MoveRows(QPointF delta);
	std::string CoalesceId() const;

	subbl::Document &doc_;
	Tool tool_ = Tool::Standard;
	double view_scale_ = 1;
	bool ctrl_ = false, shift_ = false;
	double start_angle_ = 0, start_x_ = 0, start_y_ = 0;   ///< what a rotation drag began at
	QPointF clip_start_;                                   ///< where a clip drag began, script units
	bool clip_drag_ = false;
	bool org_drag_ = false;   ///< the rotation tools' \org feature is being dragged
	bool dragging_ = false;
	int row_ = -1;              ///< the line being dragged
	QPointF grab_;              ///< where inside the line the drag started, in script coordinates
	QPointF start_view_;        ///< where the scale drag started, in screen pixels
	double start_scale_x_ = 100, start_scale_y_ = 100;
	long long drag_ = 0;        ///< counts the drags, so each one is an undo step of its own
};

}
