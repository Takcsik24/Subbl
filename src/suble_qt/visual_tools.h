// Aegisub's visual typesetting tools over Suble's pages (requirements section 7).
//
// Aegisub's Standard tool sets the position on a double-click; in Suble that double-click adds a
// bubble, and positioning by double-click is the Drag tool's, which Aegisub gives it too.
//
// Everything here works in script coordinates, the ones \pos and \fscx are written in, except the
// scale drag, which follows the mouse across the screen as Aegisub's does.
#pragma once

#include "spline.h"

#include "suble/perspective.h"

#include <QPointF>
#include <QRectF>

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

class AssDialogue;

namespace suble { class Document; }

namespace suble_qt {

class VisualTools {
public:
	enum class Tool {
		Standard,   ///< Aegisub's cross; in Suble a double-click adds a bubble instead of positioning
		Drag,       ///< Aegisub's drag: move a line, and a bubble's text with it
		RotateZ,    ///< Aegisub's rotate Z: the ring turns \frz about \org
		RotateXY,   ///< Aegisub's rotate X/Y: the grid turns \frx and \fry
		Perspective,///< arch1t3cht's perspective tool: a quad the text is fitted into
		Scale,      ///< Aegisub's scale: \fscx and \fscy follow the mouse
		Clip,       ///< Aegisub's clip: a rectangle \clip, with the rest of the page shaded
		VectorClip, ///< Aegisub's vector clip: the drawing of a \clip
	};

	/// The four Colour/Visual Tools options Aegisub draws its tools with, and plain black for shading.
	enum class Ink { LinesPrimary, LinesSecondary, HighlightPrimary, HighlightSecondary, Black };

	/// What the vector clip tool's own bar does, in Aegisub's order (visual_tool_vector_clip.h).
	enum class ClipMode {
		Drag,            ///< move the control points, or pick several with a box
		Line,            ///< append a straight line
		Bicubic,         ///< append a bezier curve
		Convert,         ///< a line becomes a curve, a curve becomes a line
		Insert,          ///< add a control point where the shape is clicked
		Remove,          ///< take one away
		Freehand,        ///< draw by hand, as a chain of lines
		FreehandSmooth,  ///< the same, rounded off when the button comes up
	};

	/// What the perspective tool's own bar switches, with the names and values arch1t3cht's fork
	/// gives them (visual_tool_perspective.h VisualToolPerspectiveSetting).
	enum PerspSetting {
		PerspOuter = 1 << 0,       ///< show the surrounding plane as well as the text's quad
		PerspLockOuter = 1 << 1,   ///< which of the two a drag holds still
		PerspGrid = 1 << 2,        ///< draw the 3D grid
		PerspLast = 1 << 3,        ///< end of the plain toggles
		PerspOrgCenter = 0 << 4,   ///< \org goes to the middle of the quad; the default
		PerspOrgNoFax = 1 << 4,    ///< \org goes where \fax can be zero
		PerspOrgKeep = 2 << 4,     ///< \org stays where it is and can be dragged
		PerspOrgMode = PerspOrgCenter | PerspOrgNoFax | PerspOrgKeep,
	};

	explicit VisualTools(suble::Document &doc) : doc_(doc) {}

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
		double pen_alpha = 1;         ///< at points[0] when `pen_alpha_end` fades the line
		/// Line only: the alpha at the far end, so the line fades along its length as Aegisub's
		/// colour arrays do (visual_tool_rotatexy.cpp). Below 0 the line is one alpha throughout.
		double pen_alpha_end = -1;
		bool dashed = false;
		bool inverted = false;        ///< Shade: shade what is inside the polygons instead of outside
	};

	/// What the screen should draw over a page, in script coordinates.
	struct Marks {
		/// A control point of the vector clip: Aegisub's small square for a bezier handle and small
		/// circle for a point the shape passes through.
		struct Point {
			QPointF at;
			bool square = false;
			int state = 0;   ///< 0 as it is, 1 one of several picked, 2 the one being moved
			bool operator==(Point const &o) const { return at == o.at && square == o.square && state == o.state; }
		};
		std::vector<Point> points;           ///< the vector clip's control points
		std::vector<Shape> shapes;           ///< what the rotation, clip and vector clip tools draw
		std::vector<QPointF> triangles;      ///< Aegisub's DRAG_BIG_TRIANGLE features (the \org point)
		std::vector<QPointF> small_circles;  ///< Aegisub's DRAG_SMALL_CIRCLE features (the clip's corners)
		size_t active_small_circle = size_t(-1);   ///< which of them is being dragged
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
	/// Ctrl snaps rotations to 30 degrees and shift holds one axis, as in Aegisub. The perspective
	/// tool uses all three: Ctrl moves the opposite corners with the one dragged, Alt snaps it to
	/// the quad's own diagonals, and Shift holds it to one of the quad's axes.
	void SetModifiers(bool ctrl, bool shift, bool alt = false) { ctrl_ = ctrl; shift_ = shift; alt_ = alt; }

	/// The perspective tool's settings, which its own bar switches.
	void SetPerspSettings(int settings);
	int PerspSettings() const { return persp_settings_; }
	bool PerspHasOuter() const { return (persp_settings_ & PerspOuter) != 0; }
	bool PerspOuterLocked() const { return PerspHasOuter() && (persp_settings_ & PerspLockOuter); }
	int PerspOrg() const { return persp_settings_ & PerspOrgMode; }
	/// Read the active line into the quad again, unless one is being dragged right now.
	void RefreshPerspective(bool force = false);
	/// Where the quad's corners are, for the tests: the text's own quad, or the plane around it.
	std::vector<QPointF> PerspectiveQuad(bool outer = false) const;
	/// The geometry the quad stands for -- angles, scales, shear and origin -- for the tests.
	suble::LineGeometry const &PerspectiveGeometry() const { return persp_; }
	/// Where the line is, tag or no tag: Aegisub's `GetLinePosition` (visual_tool.cpp), which falls
	/// back to the place the alignment and the margins put the text, so every line has a handle.
	QPointF LinePosition(AssDialogue const &line) const;
	/// The page in script units: what `\pos` is written against.
	QPointF PageSize() const;

	/// The vector clip's own mode, which its bar switches. The tool switches it back to Drag itself
	/// when a freehand shape is finished, as Aegisub does, so the bar is told through this.
	std::function<void(ClipMode)> on_clip_mode;
	void SetClipMode(ClipMode mode);
	ClipMode CurrentClipMode() const { return clip_mode_; }
	/// Read the active line's clip into the spline again, unless one is being drawn right now.
	void RefreshSpline(bool force = false);
	/// What the spline holds, for the tests.
	Spline const &spline() const { return spline_; }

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
	/// Write a tag on every selected line, as Aegisub's SetSelectedOverride does. One undo step a drag.
	void SetSelectedTag(std::string const &tag, std::string const &value);
	/// Where the rotation tools turn about: the line's \org, or its position.
	QPointF PivotOf(AssDialogue const &line) const;
	/// Write the clip rectangle from `clip_start_` to this point onto the selected lines.
	void SetClip(QPointF point);
	/// The shapes the rotation and clip tools draw for the active line.
	void AddRotateZShapes(Marks &marks, AssDialogue const &line) const;
	void AddPerspectiveShapes(Marks &marks) const;
	/// The perspective tool's mouse, which works on the corners as Aegisub's features do.
	bool PressPerspective(QPointF point);
	void MovePerspective(QPointF point);
	bool DoubleClickPerspective(QPointF point);
	/// The fork's UpdateDrag: what moving this corner does to the rest of the quad.
	void PerspDrag(int group, int index);
	void PerspUpdateInner();
	void PerspUpdateOuter();
	/// The fork's TextToPersp and InnerToText, split from the tags they read and write.
	void TextToQuad();
	bool QuadToText();
	void SaveQuad();
	void SaveOuterToLines();
	/// What the line says, and the box its text covers before any of it is applied.
	suble::LineGeometry GeometryOf(AssDialogue &line) const;
	std::pair<Vector2D, Vector2D> BaseExtents(AssDialogue &line) const;
	void AddRotateXYShapes(Marks &marks, AssDialogue const &line) const;
	void AddClipShapes(Marks &marks, AssDialogue const &line) const;
	void MoveRows(QPointF delta);
	std::string CoalesceId() const;

	/// One handle of the spline: which curve it belongs to and which of its points it is.
	struct ClipFeature {
		size_t curve = 0;
		int point = 0;
		Vector2D pos;
		bool square = false;
	};
	void MakeClipFeatures();
	void SaveSpline();
	int ClipFeatureAt(QPointF point) const;
	void AddVectorClipShapes(Marks &marks) const;
	bool PressVectorClip(QPointF point);
	void MoveVectorClip(QPointF point);
	void ReleaseVectorClip();
	/// The drawing inside a `\clip` or `\iclip` that holds one, with its scale.
	std::string DrawingOfClip(AssDialogue const &line, int &scale) const;

	suble::Document &doc_;
	Tool tool_ = Tool::Standard;
	ClipMode clip_mode_ = ClipMode::Drag;
	Spline spline_;
	std::vector<ClipFeature> clip_features_;
	std::set<size_t> picked_;        ///< the features a box or a click has picked out
	int clip_feature_ = -1;          ///< the one being moved
	int spline_row_ = -1;            ///< the line the spline was read from
	bool box_select_ = false;        ///< a box is being dragged over the features
	QPointF box_from_, box_to_;
	bool clip_inverse_ = false;   ///< the line's clip is an \iclip, so the shading is the other way
	double view_scale_ = 1;
	bool ctrl_ = false, shift_ = false, alt_ = false;
	int persp_settings_ = 0;
	std::vector<Vector2D> inner_, outer_;          ///< the two quads, in script units
	std::vector<Vector2D> old_inner_, old_outer_;  ///< where they were when the drag began
	Vector2D persp_c1_{0.25f, 0.25f}, persp_c2_{0.75f, 0.75f};   ///< the inner quad inside the outer
	suble::LineGeometry persp_;      ///< what the active line says, and what the quad makes of it
	int persp_group_ = -1;           ///< which kind of feature is being dragged
	int persp_index_ = 0;            ///< which corner of it
	QPointF persp_grab_;             ///< the step from the press to the feature it grabbed
	Vector2D persp_center_;          ///< where the middle feature has been dragged to
	int persp_row_ = -1;             ///< the line the quad was read from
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
