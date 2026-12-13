#include "visual_tools.h"

#include "subbl/bubble.h"
#include "subbl/bubble_lines.h"
#include "subbl/document.h"

#include "ass_dialogue.h"
#include "ass_file.h"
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

VisualTools::Marks VisualTools::MarksFor(size_t page) const {
	Marks marks;
	if (tool_ != Tool::Drag && tool_ != Tool::Scale) return marks;
	const int active = doc_.ActiveRow();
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
