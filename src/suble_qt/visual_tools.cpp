#include "visual_tools.h"

#include "suble/bubble.h"
#include "suble/bubble_lines.h"
#include "suble/document.h"

#include "ass_dialogue.h"
#include "ass_file.h"
#include "ass_style.h"
#include "ass_override.h"
#include "suble/tag_edit.h"
#include "spline_curve.h"

#include <QFont>
#include <QFontMetricsF>
#include <QLineF>

#include <algorithm>
#include <limits>
#include <set>
#include <cmath>

#include <libaegisub/format.h>

namespace suble_qt {
namespace {

/// How near a line's own position a press counts as grabbing it, in script units.
constexpr double kGrabRadius = 12;

/// Aegisub keeps its own pi in these tools (visual_tool_rotatez.cpp); MSVC has no kPi without a
/// define, so Suble does the same.
constexpr double kPi = 3.1415926535897932;

/// A number for a tag, with no trailing zeroes.
std::string Num(double value) {
	std::string text = agi::format("%.2f", value);
	while (!text.empty() && text.back() == '0') text.pop_back();
	if (!text.empty() && text.back() == '.') text.pop_back();
	return text.empty() || text == "-0" ? "0" : text;
}

/// Aegisub writes the rotation angles with "%.4g".
std::string Num4(double value) {
	std::string text = agi::format("%.4g", value);
	return text.empty() ? "0" : text;
}

/// Write a tag into the line's first override block, as Aegisub's SetOverride does.
void SetTag(AssDialogue &line, std::string const &tag, std::string const &value) {
	auto blocks = line.ParseTags();
	for (auto const &block : blocks) {
		if (block->GetType() != AssBlockType::OVERRIDE) continue;
		auto *ovr = static_cast<AssDialogueBlockOverride *>(block.get());
		ovr->Tags.erase(std::remove_if(ovr->Tags.begin(), ovr->Tags.end(),
		                               [&](AssOverrideTag const &t) { return t.Name == tag; }),
		                ovr->Tags.end());
		ovr->AddTag(tag + value);
		line.UpdateText(blocks);
		return;
	}
	// no override block yet: one goes at the front of the line
	line.Text = "{" + tag + value + "}" + line.Text.get();
}

/// The parameters of the first `name` tag in the line, or nothing.
std::optional<std::vector<double>> NumbersOf(AssDialogue const &line, std::string const &name) {
	for (auto const &block : const_cast<AssDialogue &>(line).ParseTags()) {
		if (block->GetType() != AssBlockType::OVERRIDE) continue;
		for (auto const &tag : static_cast<AssDialogueBlockOverride *>(block.get())->Tags) {
			if (tag.Name != name) continue;
			std::vector<double> values;
			for (auto const &param : tag.Params) values.push_back(param.Get<double>(0.0));
			return values;
		}
	}
	return std::nullopt;
}

double NumberOf(AssDialogue const &line, std::string const &name, double fallback) {
	const auto values = NumbersOf(line, name);
	return values && !values->empty() ? values->front() : fallback;
}

}

void VisualTools::SetTool(Tool tool) {
	tool_ = tool;
	dragging_ = false;
	row_ = -1;
	spline_row_ = -1;        // the clip is read from the line again when the tool is picked
	persp_group_ = -1;
	if (tool == Tool::VectorClip) RefreshSpline(true);
	if (tool == Tool::Perspective) RefreshPerspective(true);
}

std::optional<QPointF> VisualTools::PositionOf(AssDialogue const &line) const {
	for (auto const &block : const_cast<AssDialogue &>(line).ParseTags()) {
		if (block->GetType() != AssBlockType::OVERRIDE) continue;
		for (auto const &tag : static_cast<AssDialogueBlockOverride *>(block.get())->Tags)
			if (tag.Name == "\\pos" && tag.Params.size() >= 2)
				return QPointF(tag.Params[0].Get<double>(0.0), tag.Params[1].Get<double>(0.0));
	}
	return std::nullopt;
}

QPointF VisualTools::LinePosition(AssDialogue const &line) const {
	// visual_tool.cpp GetLinePosition: \pos, else the start of \move, else where the alignment and
	// the margins put the line.
	if (auto const pos = PositionOf(line)) return *pos;
	auto &editable = const_cast<AssDialogue &>(line);
	auto blocks = editable.ParseTags();
	int align = 0;
	std::array<int, 3> margin = editable.Margin;
	for (auto const &block : blocks) {
		if (block->GetType() != AssBlockType::OVERRIDE) continue;
		for (auto const &tag : static_cast<AssDialogueBlockOverride *>(block.get())->Tags) {
			if (tag.Name == "\\move" && tag.Params.size() >= 2)
				return QPointF(tag.Params[0].Get<double>(0.0), tag.Params[1].Get<double>(0.0));
			if (tag.Name == "\\an" && !tag.Params.empty()) align = tag.Params[0].Get<int>(align);
			if (tag.Name == "\\a" && !tag.Params.empty())
				align = AssStyle::SsaToAss(tag.Params[0].Get<int>(2));
		}
	}

	const AssStyle style = suble::StyleOfLine(doc_, &editable);
	if (align <= 0 || align > 9) align = style.alignment;
	for (int i = 0; i < 3; i++)
		if (margin[i] == 0) margin[i] = style.Margin[i];

	const QPointF size = PageSize();
	const int hor = (align - 1) % 3, vert = (align - 1) / 3;
	double x = margin[0], y = margin[2];
	if (hor == 1) x = (size.x() + margin[0] - margin[1]) / 2;
	else if (hor == 2) x = size.x() - margin[1];
	if (vert == 0) y = size.y() - margin[2];
	else if (vert == 1) y = size.y() / 2;
	return QPointF(x, y);
}

int VisualTools::LineAt(size_t page, QPointF point) const {
	// A marker is a target in its own right, as Aegisub's features are, and takes a press before the
	// bubble under it; otherwise a press anywhere inside a bubble grabs the bubble. The last match
	// wins in both passes: that is the line drawn on top.
	int marker = -1, box_hit = -1;
	for (int row = 0, rows = doc_.LineCount(); row < rows; ++row) {
		AssDialogue const *line = doc_.Line(row);
		if (!line || doc_.PageOfLine(row) != page) continue;
		if (QLineF(LinePosition(*line), point).length() <= kGrabRadius) marker = row;
		if (auto const box = suble::ReadBubble(*line))
			if (point.x() >= box->x && point.x() <= box->x + box->width &&
			    point.y() >= box->y && point.y() <= box->y + box->height)
				box_hit = row;
	}
	return marker >= 0 ? marker : box_hit;
}

bool VisualTools::Press(size_t page, QPointF point, QPointF view) {
	++drag_;
	if (tool_ == Tool::Scale) {
		const int row = doc_.ActiveRow();
		AssDialogue const *line = row >= 0 ? doc_.Line(row) : nullptr;
		if (!line) return false;
		const auto box = suble::ReadBubble(*line);
		start_scale_x_ = box ? box->width : 100;
		start_scale_y_ = box ? box->height : 100;
		if (!box) {
			// not a bubble: read the tags straight off the line
			for (auto const &block : const_cast<AssDialogue *>(line)->ParseTags()) {
				if (block->GetType() != AssBlockType::OVERRIDE) continue;
				for (auto const &tag : static_cast<AssDialogueBlockOverride *>(block.get())->Tags) {
					if (tag.Name == "\\fscx") start_scale_x_ = tag.Params[0].Get<double>(100.0);
					if (tag.Name == "\\fscy") start_scale_y_ = tag.Params[0].Get<double>(100.0);
				}
			}
		}
		row_ = row;
		start_view_ = view;
		dragging_ = true;
		return true;
	}

	if (tool_ == Tool::RotateZ || tool_ == Tool::RotateXY) {
		const int row = doc_.ActiveRow();
		AssDialogue const *line = row >= 0 ? doc_.Line(row) : nullptr;
		if (!line) return false;
		row_ = row;
		dragging_ = true;
		const QPointF pivot = PivotOf(*line);
		// Aegisub's \org feature is a target of its own; a press on it moves the pivot instead
		org_drag_ = QLineF(pivot, point).length() <= kGrabRadius;
		if (org_drag_) {
			grab_ = point - pivot;
			return true;
		}
		if (tool_ == Tool::RotateZ) {
			// VisualToolRotateZ::InitializeHold
			const QPointF v = pivot - point;
			start_angle_ = RotationZOf(*line) + std::atan2(v.y(), v.x()) * 180 / kPi;
		}
		else {
			// VisualToolRotateXY::InitializeHold
			const QPointF rotation = RotationXYOf(*line);
			start_x_ = rotation.x();
			start_y_ = rotation.y();
			start_view_ = view;
		}
		return true;
	}

	if (tool_ == Tool::Clip) {
		const int row = doc_.ActiveRow();
		AssDialogue const *line = row >= 0 ? doc_.Line(row) : nullptr;
		if (!line) return false;
		row_ = row;
		dragging_ = true;
		bool inverse = false;
		const QRectF clip = ClipOf(*line, inverse);
		// a press on a corner drags that corner, as Aegisub's four clip features do; anywhere else
		// starts a new rectangle (VisualToolClip::UpdateHold)
		const QPointF corners[4] = {clip.topLeft(), clip.topRight(), clip.bottomLeft(), clip.bottomRight()};
		clip_drag_ = true;
		for (int i = 0; i < 4; ++i) {
			if (QLineF(corners[i], point).length() > kGrabRadius) continue;
			clip_start_ = corners[3 - i];   // the corner across from the one grabbed stays put
			clip_drag_ = false;
			break;
		}
		if (clip_drag_) clip_start_ = point;
		SetClip(point);
		return true;
	}

	if (tool_ == Tool::Perspective) {
		const int row = doc_.ActiveRow();
		if (row < 0 || doc_.PageOfLine(row) != page) return false;
		row_ = row;
		return PressPerspective(point);
	}

	if (tool_ == Tool::VectorClip) {
		const int row = doc_.ActiveRow();
		if (row < 0 || doc_.PageOfLine(row) != page) return false;
		row_ = row;
		RefreshSpline();
		dragging_ = PressVectorClip(point);
		return true;   // the tool takes the press either way: a click is its own action in some modes
	}

	if (tool_ != Tool::Drag) return false;
	const int row = LineAt(page, point);
	if (row < 0) return false;
	// Aegisub's drag tool selects the line whose marker was grabbed
	doc_.SetSelection({row}, row);
	grab_ = point - LinePosition(*doc_.Line(row));
	row_ = row;
	dragging_ = true;
	return true;
}

void VisualTools::MoveRows(QPointF delta) {
	AssDialogue *line = row_ >= 0 ? doc_.Line(row_) : nullptr;
	if (!line) return;
	std::vector<int> rows{row_};
	doc_.Edit();
	auto move = [this](AssDialogue &moved, QPointF step) {
		// VisualToolDrag::UpdateDrag writes \pos whether the line had one or not
		if (suble::MoveLine(moved, step.x(), step.y())) return;
		const QPointF to = LinePosition(moved) + step;
		SetTag(moved, "\\pos", "(" + Num(to.x()) + "," + Num(to.y()) + ")");
	};
	move(*line, delta);
	// a bubble takes its text line along, when that is asked for
	if (linked_move) {
		if (auto const serial = suble::ParseSerial(line->Effect.get()))
			if (serial->kind == suble::SerialKind::Bubble)
				for (int text_row : suble::RowsOfSerial(doc_.Ass(), {suble::SerialKind::Text, serial->number}))
					if (AssDialogue *text = doc_.Line(text_row)) {
						move(*text, delta);
						rows.push_back(text_row);
					}
	}
	doc_.Commit("visual typesetting", suble::DocumentChange::Kind::LineText, rows, CoalesceId());
}

void VisualTools::Move(QPointF point, QPointF view) {
	if (!dragging_) return;
	AssDialogue *line = row_ >= 0 ? doc_.Line(row_) : nullptr;
	if (!line) return;

	if (tool_ == Tool::Scale) {
		// Aegisub's scale tool: the scale follows the mouse across the screen, 1.25% to the pixel,
		// never below zero (visual_tool_scale.cpp UpdateHold)
		const QPointF delta = view - start_view_;
		const double x = std::max(0.0, start_scale_x_ + delta.x() * 1.25);
		const double y = std::max(0.0, start_scale_y_ - delta.y() * 1.25);
		doc_.Edit();
		SetTag(*line, "\\fscx", Num(x));
		SetTag(*line, "\\fscy", Num(y));
		doc_.Commit("visual typesetting", suble::DocumentChange::Kind::LineText, {row_}, CoalesceId());
		return;
	}

	if (tool_ == Tool::RotateZ || tool_ == Tool::RotateXY) {
		if (org_drag_) {
			// VisualToolRotateZ::UpdateDrag: every selected line's \org moves by the same step
			const QPointF wanted = point - grab_;
			const QPointF delta = wanted - PivotOf(*line);
			std::vector<int> rows = doc_.Selection();
			if (rows.empty()) rows.push_back(row_);
			doc_.Edit();
			std::vector<int> touched;
			for (int row : rows)
				if (AssDialogue *selected = doc_.Line(row)) {
					const QPointF pivot = PivotOf(*selected) + delta;
					SetTag(*selected, "\\org", "(" + Num(pivot.x()) + "," + Num(pivot.y()) + ")");
					touched.push_back(row);
				}
			doc_.Commit("visual typesetting", suble::DocumentChange::Kind::LineText, touched, CoalesceId());
			return;
		}
		if (tool_ == Tool::RotateZ) {
			// VisualToolRotateZ::UpdateHold
			const QPointF v = PivotOf(*line) - point;
			double angle = start_angle_ - std::atan2(v.y(), v.x()) * 180 / kPi;
			if (ctrl_) angle = std::floor(angle / 30 + 0.5) * 30;
			angle = std::fmod(angle + 360, 360);
			SetSelectedTag("\\frz", Num4(angle));
			return;
		}
		// VisualToolRotateXY::UpdateHold: twice the mouse step, shift holds the larger axis
		QPointF delta = (view - start_view_) * 2 / view_scale_;
		if (shift_) {
			if (std::abs(delta.x()) >= std::abs(delta.y())) delta.setY(0);
			else delta.setX(0);
		}
		double x = start_x_ - delta.y(), y = start_y_ + delta.x();
		if (ctrl_) {
			x = std::floor(x / 30 + 0.5) * 30;
			y = std::floor(y / 30 + 0.5) * 30;
		}
		x = std::fmod(x + 360, 360);
		y = std::fmod(y + 360, 360);
		SetSelectedTag("\\frx", Num4(x));
		SetSelectedTag("\\fry", Num4(y));
		return;
	}

	if (tool_ == Tool::Clip) { SetClip(point); return; }
	if (tool_ == Tool::Perspective) { MovePerspective(point); return; }
	if (tool_ == Tool::VectorClip) { MoveVectorClip(point); return; }

	if (tool_ != Tool::Drag) return;
	MoveRows(point - grab_ - LinePosition(*line));
}

void VisualTools::Release() {
	if (tool_ == Tool::VectorClip) ReleaseVectorClip();
	if (tool_ == Tool::Perspective && persp_group_ >= 0) {
		// the fork's EndDrag: the quad is where the next drag starts from, and the plane is saved
		SaveQuad();
		SaveOuterToLines();
		persp_group_ = -1;
	}
	dragging_ = false;
	org_drag_ = false;
	row_ = -1;
}

std::string VisualTools::CoalesceId() const {
	// one undo step per drag: the id changes when the next drag starts
	return "visual typesetting " + std::to_string(drag_);
}

bool VisualTools::DoubleClick(size_t page, QPointF point) {
	// Aegisub's VisualToolDrag::OnDoubleClick: the whole selection moves by the step that puts the
	// active line under the mouse, and the commit is called "positioning".
	if (tool_ == Tool::Perspective) {
		const int active = doc_.ActiveRow();
		if (active < 0 || doc_.PageOfLine(active) != page) return false;
		return DoubleClickPerspective(point);
	}
	if (tool_ != Tool::Drag) return false;
	const int active = doc_.ActiveRow();
	AssDialogue *line = active >= 0 ? doc_.Line(active) : nullptr;
	if (!line || doc_.PageOfLine(active) != page) return false;
	const auto pos = PositionOf(*line);
	const QPointF delta = point - pos.value_or(QPointF(0, 0));

	std::vector<int> rows = doc_.Selection();
	if (rows.empty()) rows.push_back(active);
	std::vector<int> touched;
	doc_.Edit();
	for (int row : rows) {
		AssDialogue *selected = doc_.Line(row);
		if (!selected) continue;
		if (PositionOf(*selected))
			suble::MoveLine(*selected, delta.x(), delta.y());
		else   // no \pos yet: the line goes where it was clicked
			SetTag(*selected, "\\pos", "(" + Num(point.x()) + "," + Num(point.y()) + ")");
		touched.push_back(row);
		if (!linked_move) continue;
		if (auto const serial = suble::ParseSerial(selected->Effect.get()))
			if (serial->kind == suble::SerialKind::Bubble)
				for (int text_row : suble::RowsOfSerial(doc_.Ass(), {suble::SerialKind::Text, serial->number}))
					if (AssDialogue *text = doc_.Line(text_row)) {
						suble::MoveLine(*text, delta.x(), delta.y());
						touched.push_back(text_row);
					}
	}
	doc_.Commit("positioning", suble::DocumentChange::Kind::LineText, touched);
	return true;
}

QPointF VisualTools::PivotOf(AssDialogue const &line) const {
	if (const auto org = OriginOf(line)) return *org;
	return PositionOf(line).value_or(QPointF(0, 0));
}

void VisualTools::SetClip(QPointF point) {
	// VisualToolClip::UpdateHold and CommitHold: the rectangle is kept inside the page, and the line
	// keeps \iclip when it had one
	const QPointF page = PageSize();
	const QPointF corner(std::clamp(point.x(), 0.0, page.x()), std::clamp(point.y(), 0.0, page.y()));
	const QRectF clip = QRectF(clip_start_, corner).normalized();
	const std::string value = "(" + Num(clip.left()) + "," + Num(clip.top()) + "," +
	                          Num(clip.right()) + "," + Num(clip.bottom()) + ")";

	std::vector<int> rows = doc_.Selection();
	if (rows.empty() && row_ >= 0) rows.push_back(row_);
	doc_.Edit();
	std::vector<int> touched;
	for (int row : rows)
		if (AssDialogue *line = doc_.Line(row)) {
			const bool inverse = line->Text.get().find("\\iclip") != std::string::npos;
			SetTag(*line, inverse ? "\\iclip" : "\\clip", value);
			touched.push_back(row);
		}
	doc_.Commit("visual typesetting", suble::DocumentChange::Kind::LineText, touched, CoalesceId());
}

std::optional<size_t> VisualTools::ActivePage() const {
	const int active = doc_.ActiveRow();
	if (active < 0) return std::nullopt;
	return doc_.PageOfLine(active);
}

std::optional<QPointF> VisualTools::OriginOf(AssDialogue const &line) const {
	const auto values = NumbersOf(line, "\\org");
	if (!values || values->size() < 2) return std::nullopt;
	return QPointF((*values)[0], (*values)[1]);
}

/// Aegisub's GetLineRotation: the style's angle, then what the line's own tags say.
QPointF VisualTools::RotationXYOf(AssDialogue const &line) const {
	return QPointF(NumberOf(line, "\\frx", 0), NumberOf(line, "\\fry", 0));
}

double VisualTools::RotationZOf(AssDialogue const &line) const {
	double angle = 0;
	if (AssStyle const *style = const_cast<AssFile &>(doc_.Ass()).GetStyle(line.Style))
		angle = style->angle;
	if (const auto frz = NumbersOf(line, "\\frz")) return frz->empty() ? angle : frz->front();
	if (const auto fr = NumbersOf(line, "\\fr")) return fr->empty() ? angle : fr->front();
	return angle;
}

/// Aegisub's GetLineClip: the rectangle of a four-number \clip or \iclip, else the whole page.
QRectF VisualTools::ClipOf(AssDialogue const &line, bool &inverse) const {
	inverse = false;
	auto values = NumbersOf(line, "\\iclip");
	if (values) inverse = true;
	else values = NumbersOf(line, "\\clip");
	if (values && values->size() == 4)
		return QRectF(QPointF((*values)[0], (*values)[1]), QPointF((*values)[2], (*values)[3])).normalized();
	const auto page = PageSize();
	return QRectF(0, 0, page.x(), page.y());
}

/// The page in script units: what `\pos` is written against.
QPointF VisualTools::PageSize() const {
	const auto page = ActivePage();
	const auto &pages = doc_.Proj().pages;
	if (!page || *page >= pages.size()) return QPointF(0, 0);
	const auto rect = suble::ScriptPage(doc_.Ass(), pages[*page].width, pages[*page].height);
	return QPointF(rect.width, rect.height);
}

void VisualTools::SetSelectedTag(std::string const &tag, std::string const &value) {
	std::vector<int> rows = doc_.Selection();
	const int active = doc_.ActiveRow();
	if (rows.empty() && active >= 0) rows.push_back(active);
	if (rows.empty()) return;
	doc_.Edit();
	std::vector<int> touched;
	for (int row : rows)
		if (AssDialogue *line = doc_.Line(row)) {
			SetTag(*line, tag, value);
			touched.push_back(row);
		}
	doc_.Commit("visual typesetting", suble::DocumentChange::Kind::LineText, touched, CoalesceId());
}


namespace {

/// The projection Aegisub's tools draw a rotated line with (gl_wrap.cpp SetRotation): the point is
/// sheared, scaled, turned about Z, X and Y, and then thrown onto the screen through a perspective
/// 2500 units away. A point on the plane comes out where it is when nothing is rotated.
/// `pz` is the point's distance out of the plane: the shear and \fscx \fscy leave it alone, as
/// gl_wrap's matrices do, and only the rotation and the perspective move it.
/// A point of the grid before the perspective divide, kept the way OpenGL keeps it: the screen place
/// scaled up by the distance, and that distance. Nothing at or behind the viewer can be drawn, and a
/// line that runs past them has to be cut there, which is what GL does for Aegisub and what has to be
/// done by hand here; without it the far half of a turned grid folds back over the picture.
struct Placed {
	double x = 0, y = 0;    ///< the screen place times `depth`
	double depth = 1;       ///< how far in front of the viewer, who sits 2500 back
	QPointF At() const { return QPointF(x / depth, y / depth); }
};

Placed Place(QPointF p, double rx, double ry, double rz, double fscx, double fscy,
             double fax, double fay, double pz = 0) {
	const double rad = kPi / 180;
	double x = (p.x() + fax * p.y()) * fscx / 100;
	double y = (p.y() + fay * p.x()) * fscy / 100;
	double z = pz;

	double c = std::cos(rz * rad), s = std::sin(rz * rad);
	double nx = x * c + y * s, ny = -x * s + y * c;
	x = nx; y = ny;

	c = std::cos(rx * rad); s = std::sin(rx * rad);
	double nz = -y * s + z * c;
	y = y * c + z * s;
	z = nz;

	// `glRotatef(y, 0, -1, 0)`: a turn of -y about +Y, which is the same way round as the quad's own
	// `Vector3D::RotateY(angle_y)` in perspective.cpp. Turning the other way leaves the grid in a
	// plane of its own, crossing the quad instead of lying in it.
	c = std::cos(ry * rad); s = std::sin(ry * rad);
	nx = x * c - z * s;
	z = x * s + z * c;
	x = nx;

	z *= 8;   // gl.SetScale(1, 1, 8 / zScale), and Suble has no layout resolution of its own
	return {x * 2500, y * 2500, z + 2500};
}

QPointF Project(QPointF p, double rx, double ry, double rz, double fscx, double fscy,
                double fax, double fay, double pz = 0) {
	const Placed placed = Place(p, rx, ry, rz, fscx, fscy, fax, fay, pz);
	if (std::abs(placed.depth) < 1) return QPointF(placed.x / 2500, placed.y / 2500);
	return placed.At();
}

/// The part of the segment in front of the viewer, cut at the near plane as GL cuts it. False when
/// none of it is there and nothing should be drawn.
bool ClipToView(Placed a, Placed b, QPointF &from, QPointF &to) {
	const double near_plane = 1;
	const bool a_in = a.depth > near_plane, b_in = b.depth > near_plane;
	if (!a_in && !b_in) return false;
	if (!a_in || !b_in) {
		// the crossing point, worked out before the divide so the perspective stays right
		Placed &out = a_in ? b : a;
		const Placed &in = a_in ? a : b;
		const double t = (near_plane - out.depth) / (in.depth - out.depth);
		out = {out.x + (in.x - out.x) * t, out.y + (in.y - out.y) * t, near_plane};
	}
	from = a.At();
	to = b.At();
	return true;
}

}

void VisualTools::AddRotateZShapes(Marks &marks, AssDialogue const &line) const {
	// visual_tool_rotatez.cpp Draw(): a ring round the pivot with six markers outside it, the line
	// through the pivot at the current angle, and the line out to where the text sits.
	const QPointF pivot = PivotOf(line);
	const QPointF pos = PositionOf(line).value_or(pivot);
	const double angle = RotationZOf(line);
	const double real = QLineF(pivot, pos).length() * view_scale_;
	const double radius = std::max(50.0, real);   // in screen pixels, as Aegisub keeps it

	Shape ring;
	ring.kind = Shape::Kind::Ring;
	ring.points = {pivot};
	ring.radius = radius + 4;
	ring.inner = radius - 4;
	ring.fill = Ink::HighlightPrimary;
	ring.fill_alpha = 0.3;
	marks.shapes.push_back(ring);

	for (int i = 0; i < 6; ++i) {
		Shape marker = ring;
		marker.radius = radius + 30;
		marker.inner = radius + 12;
		marker.from_angle = i * 60.0 - 15;
		marker.span = 30;
		marks.shapes.push_back(marker);
	}

	// the baseline through the pivot, and the small circles where it meets the ring
	const double rad = angle * kPi / 180;
	const QPointF along(std::cos(-rad), std::sin(-rad));
	const double units = radius / view_scale_;
	Shape baseline;
	baseline.kind = Shape::Kind::Line;
	baseline.points = {pivot - along * units, pivot + along * units};
	baseline.pen = Ink::LinesPrimary;
	baseline.pen_width = 2;
	marks.shapes.push_back(baseline);

	if (pivot != pos) {
		const QPointF v = pos - pivot;
		const double turned = rad - std::atan2(v.y(), v.x());
		const QPointF at = pivot + QPointF(std::cos(-turned), std::sin(-turned)) * QLineF(pivot, pos).length();
		Shape to_text = baseline;
		to_text.points = {pivot, at};
		marks.shapes.push_back(to_text);
		Shape under = baseline;
		under.points = {at - along * (20 / view_scale_), at + along * (20 / view_scale_)};
		marks.shapes.push_back(under);
	}

	for (double side : {1.0, -1.0}) {
		Shape dot;
		dot.kind = Shape::Kind::Circle;
		dot.points = {pivot + along * units * side};
		dot.radius = 4;
		dot.fill = Ink::HighlightPrimary;
		dot.fill_alpha = 0.3;
		marks.shapes.push_back(dot);
	}
	marks.triangles.push_back(pivot);
}

void VisualTools::AddRotateXYShapes(Marks &marks, AssDialogue const &line) const {
	// visual_tool_rotatexy.cpp Draw(): a grid of 31 lines each way, the three axis vectors and the
	// arrow tops. The grid's colour array gives each line full strength where it crosses the centre
	// axes and nothing at its far ends, on top of a dimming the further out the line sits.
	const QPointF pivot = PivotOf(line);
	const QPointF rotation = RotationXYOf(line);
	const double rz = RotationZOf(line);
	const double fscx = NumberOf(line, "\\fscx", 100), fscy = NumberOf(line, "\\fscy", 100);
	const double fax = NumberOf(line, "\\fax", 0), fay = NumberOf(line, "\\fay", 0);
	auto place = [&](double x, double y, double z = 0) {
		return Place(QPointF(x, y), rotation.x(), rotation.y(), rz, fscx, fscy, fax, fay, z);
	};
	auto at = [&](double x, double y, double z = 0) { return pivot + place(x, y, z).At(); };
	/// A line of the grid or an axis, cut where it would pass behind the viewer.
	auto stroke_placed = [&](Placed a, Placed b, Ink ink, double alpha, double alpha_end) {
		QPointF from, to;
		if (!ClipToView(a, b, from, to)) return;
		Shape line;
		line.kind = Shape::Kind::Line;
		line.points = {pivot + from, pivot + to};
		line.pen = ink;
		line.pen_width = 2;
		line.pen_alpha = alpha;
		line.pen_alpha_end = alpha_end;
		marks.shapes.push_back(line);
	};

	const int radius = 15, spacing = 20, half_line = spacing * (radius + 1);
	const double fade_factor = 0.9 / radius;
	for (int i = -radius; i <= radius; ++i) {
		const double pos = spacing * i;
		const double alpha = 1 - std::abs(i) * fade_factor;
		// each line is drawn as its two halves, so both fade outwards from the centre axes
		for (int axis = 0; axis < 2; ++axis)
			for (int side = -1; side <= 1; side += 2) {
				const double end = side * double(half_line);
				if (axis == 0) stroke_placed(place(pos, 0), place(pos, end), Ink::LinesSecondary, alpha, 0);
				else stroke_placed(place(0, pos), place(end, pos), Ink::LinesSecondary, alpha, 0);
			}
	}

	// the three axes, 50 units each, the third one coming out of the page
	auto stroke = [&](Placed from, Placed to) {
		stroke_placed(from, to, Ink::LinesPrimary, 1, -1);
	};
	stroke(place(0, 0), place(50, 0, 0));
	stroke(place(0, 0), place(0, 50, 0));
	stroke(place(0, 0), place(0, 0, 50));

	// The arrow tops, exactly as Aegisub puts them on the screen: the array reads as a strip round
	// the back of each head, but it is drawn with GL_LINES, so what comes out is three separate
	// segments per axis and the fourth corner is never joined.
	static const double arrows[54] = {
		60,  0,  0,   50, -3, -3,
		50,  3, -3,   50,  3,  3,
		50, -3,  3,   50, -3, -3,

		 0, 60,  0,   -3, 50, -3,
		 3, 50, -3,    3, 50,  3,
		-3, 50,  3,   -3, 50, -3,

		 0,  0, 60,   -3, -3, 50,
		 3, -3, 50,    3,  3, 50,
		-3,  3, 50,   -3, -3, 50,
	};
	for (int seg = 0; seg < 9; ++seg) {
		const double *a = arrows + seg * 6;
		stroke(place(a[0], a[1], a[2]), place(a[3], a[4], a[5]));
	}

	marks.triangles.push_back(pivot);
}

void VisualTools::AddClipShapes(Marks &marks, AssDialogue const &line) const {
	// visual_tool_clip.cpp Draw(): the rectangle itself, the page outside it shaded, and a feature
	// on each corner.
	bool inverse = false;
	const QRectF clip = ClipOf(line, inverse);

	Shape shade;
	shade.kind = Shape::Kind::Shade;
	shade.points = {clip.topLeft(), clip.topRight(), clip.bottomRight(), clip.bottomLeft()};
	shade.counts = {4};
	shade.inverted = inverse;
	shade.fill = Ink::Black;
	shade.fill_alpha = -1;   // the Shaded Area option decides
	shade.pen_width = 0;
	marks.shapes.push_back(shade);

	Shape rect;
	rect.kind = Shape::Kind::Rect;
	rect.points = {clip.topLeft(), clip.bottomRight()};
	rect.pen = Ink::LinesPrimary;
	rect.pen_width = 2;
	marks.shapes.push_back(rect);

	// ClipCorner is a DRAG_SMALL_CIRCLE feature; the one being dragged is Aegisub's active feature
	// (a new rectangle being drawn has none): the corner across from the one that stays put
	for (QPointF const &corner : {clip.topLeft(), clip.topRight(), clip.bottomLeft(), clip.bottomRight()}) {
		if (dragging_ && !clip_drag_ && corner.x() != clip_start_.x() && corner.y() != clip_start_.y())
			marks.active_small_circle = marks.small_circles.size();
		marks.small_circles.push_back(corner);
	}
}

VisualTools::Marks VisualTools::MarksFor(size_t page) const {
	Marks marks;
	const int active = doc_.ActiveRow();
	if (tool_ == Tool::VectorClip) {
		AssDialogue const *line = active >= 0 ? doc_.Line(active) : nullptr;
		if (!line || doc_.PageOfLine(active) != page) return marks;
		AddVectorClipShapes(marks);
		return marks;
	}
	if (tool_ == Tool::Perspective) {
		AssDialogue const *line = active >= 0 ? doc_.Line(active) : nullptr;
		if (!line || doc_.PageOfLine(active) != page) return marks;
		AddPerspectiveShapes(marks);
		return marks;
	}
	if (tool_ == Tool::RotateZ || tool_ == Tool::RotateXY || tool_ == Tool::Clip) {
		// these draw for the active line alone, on the page that line is on
		AssDialogue const *line = active >= 0 ? doc_.Line(active) : nullptr;
		if (!line || doc_.PageOfLine(active) != page) return marks;
		if (tool_ == Tool::RotateZ) AddRotateZShapes(marks, *line);
		else if (tool_ == Tool::RotateXY) AddRotateXYShapes(marks, *line);
		else AddClipShapes(marks, *line);
		return marks;
	}
	if (tool_ != Tool::Drag && tool_ != Tool::Scale) return marks;
	const auto rows = doc_.Selection();
	const std::set<int> selection(rows.begin(), rows.end());
	for (int row = 0, rows = doc_.LineCount(); row < rows; ++row) {
		AssDialogue const *line = doc_.Line(row);
		if (!line || doc_.PageOfLine(row) != page) continue;
		const QPointF at = LinePosition(*line);
		const auto pos = std::optional<QPointF>(at);
		if (tool_ == Tool::Drag) {
			// Aegisub colours a feature by what it belongs to: the one being dragged, a selected line,
			// or any other line (visual_tool.cpp DrawAllFeatures)
			if (row == row_ && dragging_) marks.active_handle = marks.handles.size();
			marks.handles.push_back(*pos);
			marks.selected.push_back(row == active || selection.count(row) > 0);
		}
		else if (row == active) {
			// Aegisub's scale tool draws its guides around the active line alone
			marks.scale_at = *pos;
			const auto box = suble::ReadBubble(*line);
			marks.scale_x = box ? box->width : 100;
			marks.scale_y = box ? box->height : 100;
			if (!box) {
				for (auto const &block : const_cast<AssDialogue *>(line)->ParseTags()) {
					if (block->GetType() != AssBlockType::OVERRIDE) continue;
					for (auto const &tag : static_cast<AssDialogueBlockOverride *>(block.get())->Tags) {
						if (tag.Name == "\\fscx") marks.scale_x = tag.Params[0].Get<double>(100.0);
						if (tag.Name == "\\fscy") marks.scale_y = tag.Params[0].Get<double>(100.0);
					}
				}
			}
		}
	}
	return marks;
}


// ---- The vector clip (visual_tool_vector_clip.cpp) ----

namespace {

/// How near a control point a press has to be, in screen pixels, as Aegisub's features are sized.
constexpr double kClipGrab = 8;

Vector2D ToVector(QPointF point) { return Vector2D(float(point.x()), float(point.y())); }
QPointF ToPoint(Vector2D v) { return QPointF(v.X(), v.Y()); }

}

/// The text inside the line's `\clip` or `\iclip` when it holds a drawing rather than four numbers,
/// and the scale in front of it. Aegisub reads it from the parsed tag; Suble keeps the text as the
/// person wrote it, so it is taken from the line itself.
std::string VisualTools::DrawingOfClip(AssDialogue const &line, int &scale) const {
	scale = 1;
	for (auto const &block : const_cast<AssDialogue &>(line).ParseTags()) {
		if (block->GetType() != AssBlockType::OVERRIDE) continue;
		for (auto const &tag : static_cast<AssDialogueBlockOverride *>(block.get())->Tags) {
			if (tag.Name != "\\clip" && tag.Name != "\\iclip") continue;
			if (tag.Params.size() == 1) return tag.Params[0].Get<std::string>("");
			if (tag.Params.size() == 2) {
				scale = std::max(1, tag.Params[0].Get<int>(1));
				return tag.Params[1].Get<std::string>("");
			}
		}
	}
	return "";
}

void VisualTools::SetClipMode(ClipMode mode) {
	const bool changed = clip_mode_ != mode;
	clip_mode_ = mode;
	picked_.clear();
	clip_feature_ = -1;
	if (changed && on_clip_mode) on_clip_mode(mode);
}

void VisualTools::MakeClipFeatures() {
	// VisualToolVectorClip::MakeFeature: a bezier shows its two handles as squares and its end as a
	// circle; a line or a move shows one circle.
	clip_features_.clear();
	picked_.clear();
	clip_feature_ = -1;
	for (size_t i = 0; i < spline_.size(); ++i) {
		SplineCurve const &curve = spline_[i];
		if (curve.type == SplineCurve::POINT) clip_features_.push_back({i, 0, curve.p1, false});
		else if (curve.type == SplineCurve::LINE) clip_features_.push_back({i, 1, curve.p2, false});
		else {
			clip_features_.push_back({i, 1, curve.p2, true});
			clip_features_.push_back({i, 2, curve.p3, true});
			clip_features_.push_back({i, 3, curve.p4, false});
		}
	}
}

void VisualTools::RefreshSpline(bool force) {
	if (tool_ != Tool::VectorClip) return;
	if (dragging_ && !force) return;
	const int active = doc_.ActiveRow();
	if (!force && active == spline_row_) return;
	spline_row_ = active;
	spline_.clear();
	AssDialogue const *line = active >= 0 ? doc_.Line(active) : nullptr;
	if (!line) { MakeClipFeatures(); return; }

	// VisualToolBase::GetLineVectorClip: a rectangle clip is read as the drawing of that rectangle
	int scale = 1;
	std::string drawing;
	auto values = NumbersOf(*line, "\\iclip");
	bool inverse = values.has_value();
	if (!values) values = NumbersOf(*line, "\\clip");
	if (values && values->size() == 4) {
		drawing = agi::format("m %.2f %.2f l %.2f %.2f %.2f %.2f %.2f %.2f",
		                      (*values)[0], (*values)[1], (*values)[2], (*values)[1],
		                      (*values)[2], (*values)[3], (*values)[0], (*values)[3]);
	}
	else if (values) {
		// the text of the tag, which the numbers do not carry: read it off the line itself
		drawing = DrawingOfClip(*line, scale);
	}
	clip_inverse_ = inverse;
	spline_.SetScale(scale);
	spline_.DecodeFromAss(drawing);
	MakeClipFeatures();
}

void VisualTools::SaveSpline() {
	// VisualToolVectorClip::Save
	std::string value = "(";
	if (spline_.GetScale() != 1) value += std::to_string(spline_.GetScale()) + ",";
	value += spline_.EncodeToAss() + ")";

	std::vector<int> rows = doc_.Selection();
	const int active = doc_.ActiveRow();
	if (rows.empty() && active >= 0) rows.push_back(active);
	doc_.Edit();
	std::vector<int> touched;
	for (int row : rows)
		if (AssDialogue *line = doc_.Line(row)) {
			const bool inverse = line->Text.get().find("\\iclip") != std::string::npos;
			SetTag(*line, inverse ? "\\iclip" : "\\clip", value);
			touched.push_back(row);
		}
	doc_.Commit("visual typesetting", suble::DocumentChange::Kind::LineText, touched, CoalesceId());
}

int VisualTools::ClipFeatureAt(QPointF point) const {
	const double reach = kClipGrab / view_scale_;
	for (int i = int(clip_features_.size()) - 1; i >= 0; --i)
		if (QLineF(ToPoint(clip_features_[i].pos), point).length() <= reach) return i;
	return -1;
}

bool VisualTools::PressVectorClip(QPointF point) {
	const Vector2D at = ToVector(point);
	switch (clip_mode_) {
	case ClipMode::Drag: {
		clip_feature_ = ClipFeatureAt(point);
		if (clip_feature_ < 0) {
			box_select_ = true;
			box_from_ = box_to_ = point;
			picked_.clear();
			return true;
		}
		if (!picked_.count(size_t(clip_feature_))) {
			picked_.clear();
			picked_.insert(size_t(clip_feature_));
		}
		grab_ = point - ToPoint(clip_features_[clip_feature_].pos);
		return true;
	}
	case ClipMode::Line:
	case ClipMode::Bicubic: {
		// VisualToolVectorClip::InitializeHold: a new shape starts with a move, otherwise the curve
		// carries on from where the last one ended
		SplineCurve curve;
		if (spline_.empty()) {
			curve.p1 = at;
			curve.type = SplineCurve::POINT;
		}
		else {
			curve.p1 = spline_.back().EndPoint();
			curve.type = clip_mode_ == ClipMode::Line ? SplineCurve::LINE : SplineCurve::BICUBIC;
		}
		spline_.push_back(curve);
		MakeClipFeatures();
		MoveVectorClip(point);
		return true;
	}
	case ClipMode::Convert:
	case ClipMode::Insert: {
		if (spline_.empty()) return false;
		Spline::iterator curve;
		float t = 0;
		Vector2D pt;
		spline_.GetClosestParametricPoint(at, curve, t, pt);
		if (clip_mode_ == ClipMode::Convert) {
			if (curve == spline_.end()) return false;
			if (curve->type == SplineCurve::LINE) {
				curve->type = SplineCurve::BICUBIC;
				curve->p4 = curve->p2;
				curve->p2 = curve->p1 * 0.75 + curve->p4 * 0.25;
				curve->p3 = curve->p1 * 0.25 + curve->p4 * 0.75;
			}
			else if (curve->type == SplineCurve::BICUBIC) {
				curve->type = SplineCurve::LINE;
				curve->p2 = curve->p4;
			}
		}
		else if (curve == spline_.end()) {
			// the gap that closes the shape: a new line splits it
			SplineCurve ct(spline_.back().EndPoint(), spline_.front().p1);
			ct.p2 = ct.p1 * (1 - t) + ct.p2 * t;
			spline_.push_back(ct);
		}
		else {
			auto split = curve->Split(t);
			*curve = split.first;
			spline_.insert(++curve, split.second);
		}
		MakeClipFeatures();
		SaveSpline();
		return false;
	}
	case ClipMode::Remove: {
		// VisualToolVectorClip::InitializeDrag with the remove mode on
		const int which = ClipFeatureAt(point);
		if (which < 0) return false;
		auto curve = spline_.begin() + clip_features_[which].curve;
		const int which_point = clip_features_[which].point;
		if (curve->type == SplineCurve::BICUBIC && (which_point == 1 || which_point == 2)) {
			curve->type = SplineCurve::LINE;   // its handles go, so the curve becomes a line
			curve->p2 = curve->p4;
		}
		else {
			auto next = std::next(curve);
			if (next != spline_.end()) {
				if (curve->type == SplineCurve::POINT) {
					next->p1 = next->EndPoint();
					next->type = SplineCurve::POINT;
				}
				else next->p1 = curve->p1;
			}
			spline_.erase(curve);
		}
		MakeClipFeatures();
		SaveSpline();
		return false;
	}
	case ClipMode::Freehand:
	case ClipMode::FreehandSmooth:
		spline_.clear();
		spline_.emplace_back(at);
		MakeClipFeatures();
		return true;
	}
	return false;
}

void VisualTools::MoveVectorClip(QPointF point) {
	const Vector2D at = ToVector(point);
	switch (clip_mode_) {
	case ClipMode::Drag: {
		if (box_select_) {
			// the features inside the box are the picked ones, as Aegisub's box selection does
			box_to_ = point;
			const QRectF box = QRectF(box_from_, box_to_).normalized();
			picked_.clear();
			for (size_t i = 0; i < clip_features_.size(); ++i)
				if (box.contains(ToPoint(clip_features_[i].pos))) picked_.insert(i);
			return;
		}
		if (clip_feature_ < 0) return;
		const QPointF wanted = point - grab_;
		const Vector2D delta = ToVector(wanted) - clip_features_[clip_feature_].pos;
		// every picked feature moves by the same step
		std::set<size_t> moving = picked_;
		moving.insert(size_t(clip_feature_));
		for (size_t which : moving) {
			ClipFeature &feature = clip_features_[which];
			feature.pos = feature.pos + delta;
			spline_.MovePoint(spline_.begin() + feature.curve, feature.point, feature.pos);
		}
		// the spline's own joins may have moved other points with them
		for (auto &feature : clip_features_) {
			SplineCurve const &curve = spline_[feature.curve];
			feature.pos = feature.point == 0 ? curve.p1
			            : feature.point == 1 ? curve.p2
			            : feature.point == 2 ? curve.p3 : curve.p4;
		}
		SaveSpline();
		return;
	}
	case ClipMode::Line:
		if (spline_.empty()) return;
		spline_.back().EndPoint() = at;
		MakeClipFeatures();
		SaveSpline();
		return;
	case ClipMode::Bicubic: {
		if (spline_.empty()) return;
		SplineCurve &curve = spline_.back();
		curve.EndPoint() = at;
		if (spline_.size() > 1) {
			SplineCurve const &before = spline_[spline_.size() - 2];
			const float len = (curve.p4 - curve.p1).Len();
			const Vector2D along = before.type == SplineCurve::LINE ? before.p2 - before.p1
			                                                        : before.p4 - before.p3;
			curve.p2 = along.Unit() * (0.25f * len) + curve.p1;
		}
		else curve.p2 = curve.p1 * 0.75 + curve.p4 * 0.25;
		curve.p3 = curve.p1 * 0.25 + curve.p4 * 0.75;
		MakeClipFeatures();
		SaveSpline();
		return;
	}
	case ClipMode::Freehand:
	case ClipMode::FreehandSmooth: {
		if (spline_.empty()) return;
		// far enough from the last point, in the squared screen distance Aegisub uses
		const Vector2D last = spline_.back().EndPoint();
		const double len = ((last - at) * float(view_scale_)).SquareLen();
		if ((clip_mode_ == ClipMode::Freehand && len >= 900) ||
		    (clip_mode_ == ClipMode::FreehandSmooth && len >= 3600)) {
			spline_.emplace_back(last, at);
			MakeClipFeatures();
			SaveSpline();
		}
		return;
	}
	default:
		return;
	}
}

void VisualTools::ReleaseVectorClip() {
	if (box_select_) {
		box_select_ = false;
		return;
	}
	if (clip_mode_ == ClipMode::Freehand || clip_mode_ == ClipMode::FreehandSmooth) {
		if (clip_mode_ == ClipMode::FreehandSmooth) spline_.Smooth();
		MakeClipFeatures();
		SaveSpline();
		SetClipMode(ClipMode::Drag);   // Aegisub goes back to dragging when the hand is done
	}
}

void VisualTools::AddVectorClipShapes(Marks &marks) const {
	if (spline_.empty()) return;
	std::vector<int> first, count;
	auto points = const_cast<Spline &>(spline_).GetPointList(first, count);
	if (points.empty()) return;

	// the shape itself, and the page shaded outside it (or inside, for an \iclip)
	Shape shade;
	shade.kind = Shape::Kind::Shade;
	shade.fill = Ink::Black;
	shade.fill_alpha = -1;
	shade.pen = Ink::LinesPrimary;
	shade.pen_width = 2;
	shade.pen_alpha = 0.5;
	size_t at = 0;
	for (size_t path = 0; path < count.size(); ++path) {
		shade.counts.push_back(count[path]);
		for (int i = 0; i < count[path] && at + 1 < points.size(); ++i, at += 2)
			shade.points.push_back(QPointF(points[at], points[at + 1]));
	}
	shade.inverted = clip_inverse_;
	marks.shapes.push_back(shade);

	// the dashed lines that tie a bezier's handles to the shape
	for (auto const &curve : spline_) {
		if (curve.type != SplineCurve::BICUBIC) continue;
		for (auto const &pair : {std::make_pair(curve.p1, curve.p2), std::make_pair(curve.p3, curve.p4)}) {
			Shape handle;
			handle.kind = Shape::Kind::Line;
			handle.points = {ToPoint(pair.first), ToPoint(pair.second)};
			handle.pen = Ink::LinesPrimary;
			handle.pen_alpha = 0.9;
			handle.dashed = true;
			marks.shapes.push_back(handle);
		}
	}

	if (box_select_) {
		Shape box;
		box.kind = Shape::Kind::Rect;
		box.points = {box_from_, box_to_};
		box.pen = Ink::LinesPrimary;
		box.dashed = true;
		marks.shapes.push_back(box);
	}

	for (size_t i = 0; i < clip_features_.size(); ++i) {
		Marks::Point point;
		point.at = ToPoint(clip_features_[i].pos);
		point.square = clip_features_[i].square;
		point.state = int(i) == clip_feature_ ? 2 : picked_.count(i) ? 1 : 0;
		marks.points.push_back(point);
	}
}

}

// --- The perspective tool ----------------------------------------------------------------------
// Ported from arch1t3cht's Aegisub fork (branch migration06, visual_tool_perspective.cpp), which is
// where this tool lives until it reaches upstream Aegisub. The quad maths is in suble/perspective;
// what follows is the part that reads and writes the lines and works the corners.

namespace suble_qt {
namespace {

Vector2D V(QPointF p) { return Vector2D(float(p.x()), float(p.y())); }
QPointF P(Vector2D v) { return QPointF(v.X(), v.Y()); }

/// Which kind of feature a press grabbed, as the fork numbers them.
enum PerspFeature { FeatureInner = 0, FeatureOuter = 1, FeatureCenter = 2, FeatureOrg = 3 };

/// Take a tag off the line, as Aegisub's RemoveOverride does.
void RemoveTag(AssDialogue &line, std::string const &tag) {
	auto blocks = line.ParseTags();
	bool found = false;
	for (auto const &block : blocks) {
		if (block->GetType() != AssBlockType::OVERRIDE) continue;
		auto *ovr = static_cast<AssDialogueBlockOverride *>(block.get());
		const size_t before = ovr->Tags.size();
		ovr->Tags.erase(std::remove_if(ovr->Tags.begin(), ovr->Tags.end(),
		                               [&](AssOverrideTag const &t) { return t.Name == tag; }),
		                ovr->Tags.end());
		found = found || ovr->Tags.size() != before;
	}
	if (found) line.UpdateText(blocks);
}

/// The fork's WrapSetOverride: a tag that comes out at its default is taken off instead of written.
void WrapSetOverride(AssDialogue &line, std::string const &tag, double value, int precision,
                     double fallback = 0) {
	const std::string format = "%." + std::to_string(precision) + "f";
	const std::string formatted = agi::format(format.c_str(), value);
	const std::string fallback_text = agi::format(format.c_str(), fallback);
	if (formatted == fallback_text ||
	    (fallback == 0 && agi::format(format.c_str(), -value) == fallback_text))
		RemoveTag(line, tag);
	else
		SetTag(line, tag, formatted);
}

/// Aegisub measures a line's text with the system's own font metrics (auto4_base.cpp
/// CalculateTextExtents); Qt's are the same measurements from the same fonts.
bool TextExtents(AssStyle const &style, std::string const &text, double &width, double &height) {
	width = height = 0;
	const double fontsize = style.fontsize * 64;
	const double spacing = style.spacing * 64;
	QFont font(QString::fromStdString(style.font));
	font.setPixelSize(int(std::max(1.0, fontsize)));
	font.setBold(style.bold);
	font.setItalic(style.italic);
	font.setUnderline(style.underline);
	const QFontMetricsF metrics(font);
	const QString line = QString::fromStdString(text);
	if (spacing != 0) {
		// With spacing between the characters, kerning must not be used, so each one is measured
		// on its own.
		for (QChar c : line) {
			const double a = metrics.horizontalAdvance(c), b = metrics.height();
			const double scaling = fontsize / (b > 0 ? b : 1);
			width += (a + spacing) * scaling;
			height = std::max(height, b * scaling);
		}
	} else {
		const double a = metrics.horizontalAdvance(line), b = metrics.height();
		const double scaling = fontsize / (b > 0 ? b : 1);
		width = a * scaling;
		height = b * scaling;
	}
	width = style.scalex / 100 * width / 64;
	height = style.scaley / 100 * height / 64;
	return true;
}

}

std::pair<Vector2D, Vector2D> VisualTools::BaseExtents(AssDialogue &line) const {
	// visual_tool.cpp GetLineBaseExtents: a drawing is measured by its outline, text by its font,
	// both before \fscx and \fscy are applied.
	AssStyle style = suble::StyleOfLine(doc_, &line);
	style.scalex = 100;
	style.scaley = 100;

	auto blocks = line.ParseTags();
	bool drawing = false;
	int draw_scale = 1;
	std::string drawing_text;
	for (auto const &block : blocks) {
		if (block->GetType() == AssBlockType::OVERRIDE) {
			for (auto const &tag : static_cast<AssDialogueBlockOverride *>(block.get())->Tags) {
				if (tag.Name == "\\p" && !tag.Params.empty()) {
					draw_scale = tag.Params[0].Get<int>(0);
					drawing = draw_scale > 0;
				}
				if (tag.Name == "\\fs" && !tag.Params.empty())
					style.fontsize = tag.Params[0].Get<double>(style.fontsize);
				if (tag.Name == "\\fn" && !tag.Params.empty())
					style.font = tag.Params[0].Get<std::string>(style.font);
			}
		}
		if (block->GetType() == AssBlockType::DRAWING) drawing_text += block->GetText();
	}

	if (drawing) {
		Spline spline;
		spline.SetScale(draw_scale);
		spline.DecodeFromAss(drawing_text);
		if (spline.empty()) return {Vector2D(0, 0), Vector2D(0, 0)};
		float left = std::numeric_limits<float>::max(), top = std::numeric_limits<float>::max();
		float right = -std::numeric_limits<float>::max(), bottom = -std::numeric_limits<float>::max();
		for (SplineCurve const &curve : spline) {
			// the fork reads SplineCurve::AnchorPoints(); these are the same points
			std::vector<Vector2D> anchors{curve.p1};
			if (curve.type == SplineCurve::LINE) anchors.push_back(curve.p2);
			if (curve.type == SplineCurve::BICUBIC) {
				anchors.push_back(curve.p2);
				anchors.push_back(curve.p3);
				anchors.push_back(curve.p4);
			}
			for (Vector2D point : anchors) {
				left = std::min(left, point.X());
				top = std::min(top, point.Y());
				right = std::max(right, point.X());
				bottom = std::max(bottom, point.Y());
			}
		}
		return {Vector2D(left, top), Vector2D(right, bottom)};
	}

	std::string text = line.GetStrippedText();
	double width = 0, height = 0;
	size_t at = 0;
	for (;;) {
		const size_t brk = text.find("\\N", at);
		const std::string one = text.substr(at, brk == std::string::npos ? std::string::npos : brk - at);
		double line_width = 0, line_height = 0;
		if (!TextExtents(style, one, line_width, line_height)) {
			line_width = style.fontsize * double(one.size());
			line_height = style.fontsize;
		}
		width = std::max(width, line_width);
		height += line_height;
		if (brk == std::string::npos) break;
		at = brk + 2;
	}
	return {Vector2D(0, 0), Vector2D(float(width), float(height))};
}

suble::LineGeometry VisualTools::GeometryOf(AssDialogue &line) const {
	// visual_tool.cpp's GetLine... helpers: the tag if the line has one, else the style.
	const AssStyle style = suble::StyleOfLine(doc_, &line);
	suble::LineGeometry geom;
	const auto pos = PositionOf(line);
	const auto org = OriginOf(line);
	geom.pos = V(pos.value_or(QPointF(0, 0)));
	geom.org = V(org.value_or(pos.value_or(QPointF(0, 0))));
	const QPointF rotation = RotationXYOf(line);
	geom.angle_x = float(rotation.x());
	geom.angle_y = float(rotation.y());
	geom.angle_z = float(RotationZOf(line));
	geom.fax = float(NumberOf(line, "\\fax", 0));
	geom.fay = float(NumberOf(line, "\\fay", 0));
	geom.fsc = Vector2D(float(NumberOf(line, "\\fscx", style.scalex)),
	                    float(NumberOf(line, "\\fscy", style.scaley)));
	const double bord = NumberOf(line, "\\bord", style.outline_w);
	geom.bord = Vector2D(float(NumberOf(line, "\\xbord", bord)), float(NumberOf(line, "\\ybord", bord)));
	const double shad = NumberOf(line, "\\shad", style.shadow_w);
	geom.shad = Vector2D(float(NumberOf(line, "\\xshad", shad)), float(NumberOf(line, "\\yshad", shad)));
	geom.align = int(NumberOf(line, "\\an", style.alignment));
	geom.bbox = BaseExtents(line);
	return geom;
}

void VisualTools::SetPerspSettings(int settings) {
	persp_settings_ = settings;
	RefreshPerspective(true);
}

void VisualTools::PerspUpdateInner() {
	std::vector<Vector2D> uv = suble::MakeRect(persp_c1_, persp_c2_);
	for (int i = 0; i < 4; i++) inner_[i] = suble::UVToXY(outer_, uv[i]);
}

void VisualTools::PerspUpdateOuter() {
	if (!PerspHasOuter()) return;
	std::vector<Vector2D> uv = suble::MakeRect(-persp_c1_ / (persp_c2_ - persp_c1_),
	                                           (1 - persp_c1_) / (persp_c2_ - persp_c1_));
	for (int i = 0; i < 4; i++) outer_[i] = suble::UVToXY(inner_, uv[i]);
}

void VisualTools::TextToQuad() {
	// The fork's TextToPersp: the line's tags say where its four corners are, and the plane around
	// them is whatever was saved on the line last time.
	const int row = doc_.ActiveRow();
	AssDialogue *line = row >= 0 ? doc_.Line(row) : nullptr;
	if (!line) return;
	persp_row_ = row;
	persp_ = GeometryOf(*line);
	inner_ = suble::QuadFromText(persp_);
	if (outer_.size() != 4) outer_.assign(4, Vector2D(0, 0));

	for (auto const &extra : doc_.Ass().GetExtradata(line->ExtradataIds.get())) {
		if (extra.key != suble::kAmbientPlaneKey) continue;
		const auto saved = suble::ParseAmbientPlane(extra.value);
		if (!saved) break;
		const Vector2D d1 = suble::XYToUV(*saved, inner_[0]);
		const Vector2D d2 = suble::XYToUV(*saved, inner_[2]);
		if (std::isfinite(d1.X()) && std::isfinite(d1.Y()) && std::isfinite(d2.X()) && std::isfinite(d2.Y())) {
			persp_c1_ = d1;
			persp_c2_ = d2;
		}
	}
	PerspUpdateOuter();
}

bool VisualTools::QuadToText() {
	// The fork's InnerToText: the quad says what the tags are, and they go on every selected line.
	if (!suble::TextFromQuad(inner_, persp_, suble::OrgMode(PerspOrg() >> 4))) return false;

	std::vector<int> rows = doc_.Selection();
	if (rows.empty() && persp_row_ >= 0) rows.push_back(persp_row_);
	doc_.Edit();
	std::vector<int> touched;
	for (int row : rows) {
		AssDialogue *line = doc_.Line(row);
		if (!line) continue;
		const AssStyle style = suble::StyleOfLine(doc_, line);
		WrapSetOverride(*line, "\\fax", persp_.fax, 6);
		WrapSetOverride(*line, "\\fay", 0, 6);
		WrapSetOverride(*line, "\\fscx", persp_.fsc.X(), 2, style.scalex);
		WrapSetOverride(*line, "\\fscy", persp_.fsc.Y(), 2, style.scaley);
		WrapSetOverride(*line, "\\frz", persp_.angle_z, 4, style.angle);
		WrapSetOverride(*line, "\\frx", persp_.angle_x, 4);
		WrapSetOverride(*line, "\\fry", persp_.angle_y, 4);
		RemoveTag(*line, "\\bord");
		RemoveTag(*line, "\\shad");
		WrapSetOverride(*line, "\\xbord", persp_.bord.X(), 2, style.outline_w);
		WrapSetOverride(*line, "\\ybord", persp_.bord.Y(), 2, style.outline_w);
		WrapSetOverride(*line, "\\xshad", persp_.shad.X(), 2, style.shadow_w);
		WrapSetOverride(*line, "\\yshad", persp_.shad.Y(), 2, style.shadow_w);
		SetTag(*line, "\\org", "(" + Num(persp_.org.X()) + "," + Num(persp_.org.Y()) + ")");
		SetTag(*line, "\\pos", "(" + Num(persp_.pos.X()) + "," + Num(persp_.pos.Y()) + ")");
		touched.push_back(row);
	}
	doc_.Commit("visual typesetting", suble::DocumentChange::Kind::LineText, touched, CoalesceId());
	return true;
}

void VisualTools::SaveQuad() {
	old_inner_ = inner_;
	old_outer_ = outer_;
}

void VisualTools::SaveOuterToLines() {
	// The plane around the text is not a tag, so the fork keeps it in the file's extradata.
	if (!PerspHasOuter()) return;
	const auto descriptor = suble::AmbientPlaneText(outer_);
	if (!descriptor) return;
	std::vector<int> rows = doc_.Selection();
	if (rows.empty() && persp_row_ >= 0) rows.push_back(persp_row_);
	const uint32_t id = doc_.Edit().AddExtradata(suble::kAmbientPlaneKey, *descriptor);
	std::vector<int> touched;
	for (int row : rows) {
		AssDialogue *line = doc_.Line(row);
		if (!line) continue;
		std::vector<uint32_t> extra = line->ExtradataIds.get();
		std::vector<ExtradataEntry> entries = doc_.Ass().GetExtradata(extra);
		for (int i = int(entries.size()) - 1; i >= 0; i--)
			if (entries[i].key == suble::kAmbientPlaneKey)
				extra.erase(extra.begin() + i, extra.begin() + i + 1);
		extra.push_back(id);
		line->ExtradataIds = extra;
		touched.push_back(row);
	}
	doc_.Commit("visual typesetting", suble::DocumentChange::Kind::LineText, touched, CoalesceId());
}

void VisualTools::RefreshPerspective(bool force) {
	if (tool_ != Tool::Perspective) return;
	if (!force && dragging_) return;
	if (inner_.size() != 4) inner_.assign(4, Vector2D(0, 0));
	TextToQuad();
	SaveQuad();
}

std::vector<QPointF> VisualTools::PerspectiveQuad(bool outer) const {
	std::vector<QPointF> quad;
	for (Vector2D corner : outer ? outer_ : inner_) quad.push_back(P(corner));
	return quad;
}

bool VisualTools::PressPerspective(QPointF point) {
	// Aegisub picks the feature the mouse is over, the one drawn last winning. The corners of the
	// quad being dragged come first here, as the fork puts them in the list after the centre.
	RefreshPerspective();
	if (inner_.size() != 4) return false;
	persp_group_ = -1;
	double best = kGrabRadius;
	auto consider = [&](int group, int index, Vector2D at) {
		const double away = QLineF(P(at), point).length();
		if (away > best) return;
		best = away;
		persp_group_ = group;
		persp_index_ = index;
		persp_grab_ = P(at) - point;
	};
	consider(FeatureCenter, 0, suble::QuadMidpoint(inner_));
	if (PerspOrg() == PerspOrgKeep) consider(FeatureOrg, 0, persp_.org);
	for (int i = 0; i < 4; i++) {
		consider(FeatureInner, i, inner_[i]);
		if (PerspHasOuter()) consider(FeatureOuter, i, outer_[i]);
	}
	if (persp_group_ < 0) return false;
	SaveQuad();
	dragging_ = true;
	return true;
}

void VisualTools::MovePerspective(QPointF point) {
	if (persp_group_ < 0) return;
	const std::vector<Vector2D> &quad = old_inner_;
	QPointF wanted = point + persp_grab_;

	// VisualToolPerspectiveDraggableFeature::UpdateDrag: Shift holds the step to one of the quad's
	// own directions, not to the screen's, so a corner slides along the plane.
	const bool centre_moves_quad = persp_group_ == FeatureCenter && !(PerspHasOuter() && !PerspOuterLocked());
	if (shift_ && !(ctrl_ && alt_) && !centre_moves_quad && quad.size() == 4) {
		Vector2D at = persp_group_ == FeatureCenter ? suble::QuadMidpoint(quad)
		              : persp_group_ == FeatureOrg  ? persp_.org
		              : persp_group_ == FeatureInner ? old_inner_[persp_index_] : old_outer_[persp_index_];
		Vector2D step = V(wanted) - at;
		const Vector2D uv = suble::XYToUV(quad, at);
		Vector2D axis1 = (suble::UVToXY(quad, uv + Vector2D(1, 0)) - at).Unit();
		Vector2D axis2 = (suble::UVToXY(quad, uv + Vector2D(0, 1)) - at).Unit();
		const Vector2D snap1 = step.Dot(axis1) * axis1;
		const Vector2D snap2 = step.Dot(axis2) * axis2;
		step = (snap1 - step).SquareLen() <= (snap2 - step).SquareLen() ? snap1 : snap2;
		wanted = P(at + step);
	}

	if (persp_group_ == FeatureInner) inner_[persp_index_] = V(wanted);
	else if (persp_group_ == FeatureOuter) outer_[persp_index_] = V(wanted);
	else if (persp_group_ == FeatureCenter) persp_center_ = V(wanted);
	else if (persp_group_ == FeatureOrg) persp_.org = V(wanted);
	PerspDrag(persp_group_, persp_index_);
}

void VisualTools::PerspDrag(int group, int index) {
	// The fork's VisualToolPerspective::UpdateDrag, corner by corner.
	if (group == FeatureCenter) {
		const Vector2D old_center = suble::QuadMidpoint(inner_);
		const Vector2D moved = persp_center_;
		if (PerspHasOuter() && !PerspOuterLocked()) {
			const Vector2D olduv = suble::XYToUV(outer_, old_center);
			const Vector2D newuv = suble::XYToUV(outer_, moved);
			persp_c1_ = persp_c1_ + newuv - olduv;
			persp_c2_ = persp_c2_ + newuv - olduv;
			PerspUpdateInner();
		} else {
			const Vector2D step = moved - old_center;
			for (int i = 0; i < 4; i++) inner_[i] = inner_[i] + step;
			PerspUpdateOuter();
		}
	}

	std::vector<Vector2D> *changed = nullptr;
	std::vector<Vector2D> const *changed_old = nullptr;
	if (group == FeatureInner) { changed = &inner_; changed_old = &old_inner_; }
	else if (PerspHasOuter() && group == FeatureOuter) { changed = &outer_; changed_old = &old_outer_; }

	if (changed && !ctrl_) {
		// Validate: if the quad is not convex, its diagonals cross outside it.
		const Vector2D diag1 = (*changed)[2] - (*changed)[0];
		const Vector2D diag2 = (*changed)[1] - (*changed)[3];
		const Vector2D b = (*changed)[3] - (*changed)[0];
		float la1, la2;
		suble::Solve2x2(diag1.X(), diag2.X(), diag1.Y(), diag2.Y(), b.X(), b.Y(), la1, la2);
		if (la1 < 0 || la1 > 1 || -la2 < 0 || -la2 > 1) {
			TextToQuad();
			return;
		}
	}

	if (ctrl_ && changed) {
		// Ctrl moves the three other corners with the one dragged, keeping the quad symmetric.
		if (alt_) {
			if (shift_) {
				int best = -1;
				float nearest = -1;
				for (int j = 0; j < 4; j++) {
					const float away = ((*changed)[index] - (*changed_old)[j]).SquareLen();
					if (best == -1 || away < nearest) { best = j; nearest = away; }
				}
				(*changed)[index] = (*changed_old)[best];
			} else {
				const Vector2D center = suble::QuadMidpoint(*changed_old);
				Vector2D step = (*changed)[index] - center;
				const Vector2D axis1 = ((*changed_old)[0] - center).Unit();
				const Vector2D axis2 = ((*changed_old)[1] - center).Unit();
				const Vector2D snap1 = step.Dot(axis1) * axis1;
				const Vector2D snap2 = step.Dot(axis2) * axis2;
				step = (snap1 - step).SquareLen() <= (snap2 - step).SquareLen() ? snap1 : snap2;
				(*changed)[index] = center + step;
			}
		}

		const Vector2D relUV = suble::XYToUV(*changed_old, (*changed)[index]) - Vector2D(0.5, 0.5);
		for (int j = 0; j < 4; j++) {
			const Vector2D flipi(index == 1 || index == 2 ? -1 : 1, index >= 2 ? -1 : 1);
			const Vector2D flipj(j == 1 || j == 2 ? -1 : 1, j >= 2 ? -1 : 1);
			(*changed)[j] = suble::UVToXY(*changed_old, Vector2D(0.5, 0.5) + relUV * flipi * flipj);
		}

		if (PerspHasOuter()) {
			if (group == FeatureInner) {
				if (!PerspOuterLocked()) {
					persp_c1_ = suble::XYToUV(outer_, inner_[0]);
					persp_c2_ = suble::XYToUV(outer_, inner_[2]);
					PerspUpdateInner();
				} else {
					PerspUpdateOuter();
				}
			} else if (group == FeatureOuter) {
				if (PerspOuterLocked()) {
					persp_c1_ = suble::XYToUV(outer_, inner_[0]);
					persp_c2_ = suble::XYToUV(outer_, inner_[2]);
					PerspUpdateOuter();
				} else {
					PerspUpdateInner();
				}
			}
		}
	} else if (changed && PerspHasOuter()) {
		// Normally dragging one corner
		if (group == FeatureInner) {
			if (!PerspOuterLocked()) {
				const Vector2D newuv = suble::XYToUV(outer_, inner_[index]);
				persp_c1_ = Vector2D(index == 0 || index == 3 ? newuv.X() : persp_c1_.X(),
				                     index < 2 ? newuv.Y() : persp_c1_.Y());
				persp_c2_ = Vector2D(index == 0 || index == 3 ? persp_c2_.X() : newuv.X(),
				                     index < 2 ? persp_c2_.Y() : newuv.Y());
				PerspUpdateInner();
			} else {
				PerspUpdateOuter();
			}
		} else if (group == FeatureOuter) {
			if (PerspOuterLocked()) {
				Vector2D d1 = -persp_c1_ / (persp_c2_ - persp_c1_);
				Vector2D d2 = (1 - persp_c1_) / (persp_c2_ - persp_c1_);
				const Vector2D newuv = suble::XYToUV(inner_, outer_[index]);
				d1 = Vector2D(index == 0 || index == 3 ? newuv.X() : d1.X(),
				              index < 2 ? newuv.Y() : d1.Y());
				d2 = Vector2D(index == 0 || index == 3 ? d2.X() : newuv.X(),
				              index < 2 ? d2.Y() : newuv.Y());
				persp_c1_ = -d1 / (d2 - d1);
				persp_c2_ = (1 - d1) / (d2 - d1);
				PerspUpdateOuter();
			} else {
				PerspUpdateInner();
			}
		}
	}

	if (!QuadToText()) TextToQuad();
}

bool VisualTools::DoubleClickPerspective(QPointF point) {
	// The fork's OnDoubleClick: the nearest corner of the quad being worked on jumps to the mouse.
	RefreshPerspective();
	if (inner_.size() != 4) return false;
	const bool outer = PerspHasOuter() && !PerspOuterLocked();
	std::vector<Vector2D> &quad = outer ? outer_ : inner_;
	int nearest = 0;
	double best = -1;
	for (int i = 0; i < 4; i++) {
		const double away = QLineF(P(quad[i]), point).length();
		if (best < 0 || away < best) { best = away; nearest = i; }
	}
	SaveQuad();
	quad[nearest] = V(point);
	PerspDrag(outer ? FeatureOuter : FeatureInner, nearest);
	SaveQuad();
	SaveOuterToLines();
	return true;
}

void VisualTools::AddPerspectiveShapes(Marks &marks) const {
	// The fork's Draw(): the quad that is being worked on is drawn solid and the other dashed, with
	// a small circle on every corner, a triangle in the middle, and the grid when it is asked for.
	if (inner_.size() != 4) return;
	auto edge = [&](Vector2D from, Vector2D to, bool dashed) {
		Shape line;
		line.kind = Shape::Kind::Line;
		line.points = {P(from), P(to)};
		line.pen = Ink::LinesPrimary;
		line.dashed = dashed;
		marks.shapes.push_back(line);
	};
	for (int i = 0; i < 4; i++) {
		if (PerspHasOuter()) {
			edge(outer_[i], outer_[(i + 1) % 4], true);
			edge(inner_[i], inner_[(i + 1) % 4], false);
		} else {
			edge(inner_[i], inner_[(i + 1) % 4], true);
		}
	}
	for (int i = 0; i < 4; i++) {
		marks.points.push_back({P(inner_[i]), false, 0});
		if (PerspHasOuter()) marks.points.push_back({P(outer_[i]), false, 0});
	}
	marks.triangles.push_back(P(suble::QuadMidpoint(inner_)));
	if (PerspOrg() == PerspOrgKeep) marks.triangles.push_back(P(persp_.org));

	if (!(persp_settings_ & PerspGrid)) return;
	// The same grid as the rotate X/Y tool, scaled to the text's own size (the fork copies it from
	// visual_tool_rotatexy.cpp and adds that one step). It is centred on `\org`, where the fork puts
	// it, and lies in the quad's plane because it goes through the same shear, scale and turns the
	// quad's corners do -- the grid's two centre lines run along the quad's own sides.
	const double height = std::max<double>(persp_.bbox.second.Y() - persp_.bbox.first.Y(), 1.0);
	const int radius = 15, spacing = 20, half_line = spacing * (radius + 1);
	const double fade_factor = 0.9 / radius;
	const double grid_scale = height / spacing / 4;
	auto place = [&](double x, double y) {
		return Place(QPointF(x * grid_scale, y * grid_scale),
		             persp_.angle_x, persp_.angle_y, persp_.angle_z, persp_.fsc.X(), persp_.fsc.Y(),
		             persp_.fax, persp_.fay);
	};
	// A line whose geometry has collapsed says nothing about where a grid would go, so none is drawn
	// rather than a screenful of lines that are not numbers.
	const Placed centre = place(0, 0);
	if (!std::isfinite(centre.x) || !std::isfinite(centre.y) || !std::isfinite(centre.depth) ||
	    !std::isfinite(grid_scale) || !std::isfinite(persp_.org.X()) || !std::isfinite(persp_.org.Y()))
		return;
	for (int i = -radius; i <= radius; ++i) {
		const double pos = spacing * i;
		const double alpha = 1 - std::abs(i) * fade_factor;
		for (int axis = 0; axis < 2; ++axis)
			for (int side = -1; side <= 1; side += 2) {
				const double end = side * double(half_line);
				QPointF from, to;
				const Placed a = axis == 0 ? place(pos, 0) : place(0, pos);
				const Placed b = axis == 0 ? place(pos, end) : place(end, pos);
				if (!ClipToView(a, b, from, to)) continue;   // the part in front of the viewer only
				Shape half;
				half.kind = Shape::Kind::Line;
				half.points = {P(persp_.org) + from, P(persp_.org) + to};
				half.pen = Ink::LinesSecondary;
				half.pen_width = 2;
				half.pen_alpha = alpha;
				half.pen_alpha_end = 0;
				marks.shapes.push_back(half);
			}
	}
}

}
