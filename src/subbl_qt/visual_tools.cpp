#include "visual_tools.h"

#include "subbl/bubble.h"
#include "subbl/bubble_lines.h"
#include "subbl/document.h"

#include "ass_dialogue.h"
#include "ass_file.h"
#include "ass_style.h"
#include "ass_override.h"

#include <QLineF>

#include <algorithm>
#include <set>
#include <cmath>

#include <libaegisub/format.h>

namespace subbl_qt {
namespace {

/// How near a line's own position a press counts as grabbing it, in script units.
constexpr double kGrabRadius = 12;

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

int VisualTools::LineAt(size_t page, QPointF point) const {
	// A marker is a target in its own right, as Aegisub's features are, and takes a press before the
	// bubble under it; otherwise a press anywhere inside a bubble grabs the bubble. The last match
	// wins in both passes: that is the line drawn on top.
	int marker = -1, box_hit = -1;
	for (int row = 0, rows = doc_.LineCount(); row < rows; ++row) {
		AssDialogue const *line = doc_.Line(row);
		if (!line || doc_.PageOfLine(row) != page) continue;
		if (auto const pos = PositionOf(*line))
			if (QLineF(*pos, point).length() <= kGrabRadius) marker = row;
		if (auto const box = subbl::ReadBubble(*line))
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
		const auto box = subbl::ReadBubble(*line);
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
			start_angle_ = RotationZOf(*line) + std::atan2(v.y(), v.x()) * 180 / M_PI;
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

	if (tool_ != Tool::Drag) return false;
	const int row = LineAt(page, point);
	if (row < 0) return false;
	// Aegisub's drag tool selects the line whose marker was grabbed
	doc_.SetSelection({row}, row);
	const auto pos = PositionOf(*doc_.Line(row));
	grab_ = pos ? point - *pos : QPointF(0, 0);
	row_ = row;
	dragging_ = true;
	return true;
}

void VisualTools::MoveRows(QPointF delta) {
	AssDialogue *line = row_ >= 0 ? doc_.Line(row_) : nullptr;
	if (!line) return;
	std::vector<int> rows{row_};
	doc_.Edit();
	subbl::MoveLine(*line, delta.x(), delta.y());
	// a bubble takes its text line along, when that is asked for
	if (linked_move) {
		if (auto const serial = subbl::ParseSerial(line->Effect.get()))
			if (serial->kind == subbl::SerialKind::Bubble)
				for (int text_row : subbl::RowsOfSerial(doc_.Ass(), {subbl::SerialKind::Text, serial->number}))
					if (AssDialogue *text = doc_.Line(text_row)) {
						subbl::MoveLine(*text, delta.x(), delta.y());
						rows.push_back(text_row);
					}
	}
	doc_.Commit("visual typesetting", subbl::DocumentChange::Kind::LineText, rows, CoalesceId());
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
		doc_.Commit("visual typesetting", subbl::DocumentChange::Kind::LineText, {row_}, CoalesceId());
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
			doc_.Commit("visual typesetting", subbl::DocumentChange::Kind::LineText, touched, CoalesceId());
			return;
		}
		if (tool_ == Tool::RotateZ) {
			// VisualToolRotateZ::UpdateHold
			const QPointF v = PivotOf(*line) - point;
			double angle = start_angle_ - std::atan2(v.y(), v.x()) * 180 / M_PI;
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

	if (tool_ != Tool::Drag) return;
	const auto pos = PositionOf(*line);
	if (!pos) return;
	MoveRows(point - grab_ - *pos);
}

void VisualTools::Release() {
	dragging_ = false;
	row_ = -1;
}

std::string VisualTools::CoalesceId() const {
	// one undo step per drag: the id changes when the next drag starts
	return "visual typesetting " + std::to_string(drag_);
}

bool VisualTools::DoubleClick(size_t page, QPointF point) {
	// Aegisub's VisualToolDrag::OnDoubleClick: the whole selection moves by the step that puts the
	// active line under the mouse, and the commit is called "positioning".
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
			subbl::MoveLine(*selected, delta.x(), delta.y());
		else   // no \pos yet: the line goes where it was clicked
			SetTag(*selected, "\\pos", "(" + Num(point.x()) + "," + Num(point.y()) + ")");
		touched.push_back(row);
		if (!linked_move) continue;
		if (auto const serial = subbl::ParseSerial(selected->Effect.get()))
			if (serial->kind == subbl::SerialKind::Bubble)
				for (int text_row : subbl::RowsOfSerial(doc_.Ass(), {subbl::SerialKind::Text, serial->number}))
					if (AssDialogue *text = doc_.Line(text_row)) {
						subbl::MoveLine(*text, delta.x(), delta.y());
						touched.push_back(text_row);
					}
	}
	doc_.Commit("positioning", subbl::DocumentChange::Kind::LineText, touched);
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
	doc_.Commit("visual typesetting", subbl::DocumentChange::Kind::LineText, touched, CoalesceId());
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
	const auto rect = subbl::ScriptPage(doc_.Ass(), pages[*page].width, pages[*page].height);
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
	doc_.Commit("visual typesetting", subbl::DocumentChange::Kind::LineText, touched, CoalesceId());
}


namespace {

/// The projection Aegisub's tools draw a rotated line with (gl_wrap.cpp SetRotation): the point is
/// sheared, scaled, turned about Z, X and Y, and then thrown onto the screen through a perspective
/// 2500 units away. A point on the plane comes out where it is when nothing is rotated.
QPointF Project(QPointF p, double rx, double ry, double rz, double fscx, double fscy,
                double fax, double fay) {
	const double rad = M_PI / 180;
	double x = (p.x() + fax * p.y()) * fscx / 100;
	double y = (p.y() + fay * p.x()) * fscy / 100;
	double z = 0;

	double c = std::cos(rz * rad), s = std::sin(rz * rad);
	double nx = x * c + y * s, ny = -x * s + y * c;
	x = nx; y = ny;

	c = std::cos(rx * rad); s = std::sin(rx * rad);
	double nz = -y * s + z * c;
	y = y * c + z * s;
	z = nz;

	c = std::cos(ry * rad); s = std::sin(ry * rad);
	nx = x * c + z * s;
	z = z * c - x * s;
	x = nx;

	z *= 8;   // gl.SetScale(1, 1, 8 / zScale), and Subbl has no layout resolution of its own
	const double far = z + 2500;
	const double factor = std::abs(far) < 1 ? 1 : 2500 / far;
	return QPointF(x * factor, y * factor);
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
	const double rad = angle * M_PI / 180;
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
	// visual_tool_rotatexy.cpp Draw(): a grid of 31 lines each way, fading out towards its edge, and
	// the three axis arrows. Aegisub fades each line along its own length; Subbl fades it as a whole.
	const QPointF pivot = PivotOf(line);
	const QPointF rotation = RotationXYOf(line);
	const double rz = RotationZOf(line);
	const double fscx = NumberOf(line, "\\fscx", 100), fscy = NumberOf(line, "\\fscy", 100);
	const double fax = NumberOf(line, "\\fax", 0), fay = NumberOf(line, "\\fay", 0);
	auto at = [&](double x, double y) {
		return pivot + Project(QPointF(x, y), rotation.x(), rotation.y(), rz, fscx, fscy, fax, fay);
	};

	const int radius = 15, spacing = 20, half_line = spacing * (radius + 1);
	for (int i = -radius; i <= radius; ++i) {
		const double fade = 1 - double(std::abs(i)) / (radius + 1);
		const double pos = spacing * i;
		for (int axis = 0; axis < 2; ++axis) {
			Shape grid;
			grid.kind = Shape::Kind::Polyline;
			// a line in eight steps, so the perspective bends it as Aegisub's does
			for (int step = 0; step <= 8; ++step) {
				const double along = -half_line + step * (2.0 * half_line / 8);
				grid.points.push_back(axis == 0 ? at(pos, along) : at(along, pos));
			}
			grid.pen = Ink::LinesSecondary;
			grid.pen_width = 2;
			grid.pen_alpha = 0.5 * fade;
			marks.shapes.push_back(grid);
		}
	}

	// the three axes, the Z one coming out of the page
	const double rad = M_PI / 180;
	auto axis_end = [&](int which) {
		QPointF flat(which == 0 ? 50.0 : 0.0, which == 1 ? 50.0 : 0.0);
		if (which != 2) return at(flat.x(), flat.y());
		// straight out of the plane: turn the Z vector the same way and project it by hand
		const double rx = rotation.x() * rad, ry = rotation.y() * rad;
		const double z = 50 * std::cos(rx) * std::cos(ry) * 8;
		const QPointF out(50 * std::cos(rx) * std::sin(ry), -50 * std::sin(rx));
		const double factor = 2500 / (z + 2500);
		return pivot + out * factor;
	};
	for (int which = 0; which < 3; ++which) {
		Shape axis;
		axis.kind = Shape::Kind::Line;
		axis.points = {pivot, axis_end(which)};
		axis.pen = Ink::LinesPrimary;
		axis.pen_width = 2;
		marks.shapes.push_back(axis);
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

	for (QPointF const &corner : {clip.topLeft(), clip.topRight(), clip.bottomLeft(), clip.bottomRight()})
		marks.handles.push_back(corner);
	marks.selected.assign(marks.handles.size(), true);
}

VisualTools::Marks VisualTools::MarksFor(size_t page) const {
	Marks marks;
	const int active = doc_.ActiveRow();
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
		const auto pos = PositionOf(*line);
		if (!pos) continue;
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
			const auto box = subbl::ReadBubble(*line);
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

}
