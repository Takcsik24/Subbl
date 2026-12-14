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

/// Aegisub keeps its own pi in these tools (visual_tool_rotatez.cpp); MSVC has no kPi without a
/// define, so Subbl does the same.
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
	if (tool == Tool::VectorClip) RefreshSpline(true);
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
	if (tool_ == Tool::VectorClip) { MoveVectorClip(point); return; }

	if (tool_ != Tool::Drag) return;
	const auto pos = PositionOf(*line);
	if (!pos) return;
	MoveRows(point - grab_ - *pos);
}

void VisualTools::Release() {
	if (tool_ == Tool::VectorClip) ReleaseVectorClip();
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
/// `pz` is the point's distance out of the plane: the shear and \fscx \fscy leave it alone, as
/// gl_wrap's matrices do, and only the rotation and the perspective move it.
QPointF Project(QPointF p, double rx, double ry, double rz, double fscx, double fscy,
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
	auto at = [&](double x, double y, double z = 0) {
		return pivot + Project(QPointF(x, y), rotation.x(), rotation.y(), rz, fscx, fscy, fax, fay, z);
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
				Shape half;
				half.kind = Shape::Kind::Line;
				half.points = axis == 0 ? std::vector<QPointF>{at(pos, 0), at(pos, end)}
				                        : std::vector<QPointF>{at(0, pos), at(end, pos)};
				half.pen = Ink::LinesSecondary;
				half.pen_width = 2;
				half.pen_alpha = alpha;
				half.pen_alpha_end = 0;
				marks.shapes.push_back(half);
			}
	}

	// the three axes, 50 units each, the third one coming out of the page
	auto stroke = [&](QPointF from, QPointF to) {
		Shape axis;
		axis.kind = Shape::Kind::Line;
		axis.points = {from, to};
		axis.pen = Ink::LinesPrimary;
		axis.pen_width = 2;
		marks.shapes.push_back(axis);
	};
	stroke(pivot, at(50, 0, 0));
	stroke(pivot, at(0, 50, 0));
	stroke(pivot, at(0, 0, 50));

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
		stroke(at(a[0], a[1], a[2]), at(a[3], a[4], a[5]));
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
	if (tool_ == Tool::VectorClip) {
		AssDialogue const *line = active >= 0 ? doc_.Line(active) : nullptr;
		if (!line || doc_.PageOfLine(active) != page) return marks;
		AddVectorClipShapes(marks);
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


// ---- The vector clip (visual_tool_vector_clip.cpp) ----

namespace {

/// How near a control point a press has to be, in screen pixels, as Aegisub's features are sized.
constexpr double kClipGrab = 8;

Vector2D ToVector(QPointF point) { return Vector2D(float(point.x()), float(point.y())); }
QPointF ToPoint(Vector2D v) { return QPointF(v.X(), v.Y()); }

}

/// The text inside the line's `\clip` or `\iclip` when it holds a drawing rather than four numbers,
/// and the scale in front of it. Aegisub reads it from the parsed tag; Subbl keeps the text as the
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
	doc_.Commit("visual typesetting", subbl::DocumentChange::Kind::LineText, touched, CoalesceId());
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
