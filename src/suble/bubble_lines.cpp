#include "bubble_lines.h"

#include "document.h"
#include "page_layout.h"

#include "ass_dialogue.h"
#include "ass_file.h"
#include "ass_override.h"
#include "ass_style.h"

#include <algorithm>
#include <memory>

#include <libaegisub/format.h>

namespace suble {

namespace {

/// How thick a new bubble's outline should look, in page pixels. \bord is scaled by \fscx and \fscy, so
/// the tag is divided by the scale to come out at this width.
constexpr double kOutline = 3;

/// A number for a tag: no trailing zeroes, so the lines stay as short as Aegisub writes them.
std::string Num(double value) {
	std::string text = agi::format("%.2f", value);
	while (!text.empty() && text.back() == '0') text.pop_back();
	if (!text.empty() && text.back() == '.') text.pop_back();
	return text.empty() || text == "-0" ? "0" : text;
}

}

size_t BubbleBox::TextAreaCount() const {
	return shape && !shape->text_areas.empty() ? shape->text_areas.size() : 1;
}

ShapeRect BubbleBox::TextArea(size_t index) const {
	// the shape's box is 100 units wide and high, so its text area scales straight to page pixels
	const ShapeRect area = shape && !shape->text_areas.empty()
	                           ? shape->text_areas[std::min(index, shape->text_areas.size() - 1)]
	                           : ShapeRect{0, 0, 100, 100};
	return {x + area.x * width / 100, y + area.y * height / 100,
	        area.width * width / 100, area.height * height / 100};
}

std::string BubbleLineText(Shape const &shape, BubbleBox const &box) {
	// \fscx and \fscy carry the size, so the Scale tool resizes the bubble (requirements section 9)
	const double scale = (box.width + box.height) / 200;
	return "{\\an7\\pos(" + Num(box.x) + "," + Num(box.y) + ")"
	       "\\fscx" + Num(box.width) + "\\fscy" + Num(box.height) +
	       "\\c&HFFFFFF&\\3c&H000000&\\bord" + Num(scale > 0 ? kOutline / scale : kOutline) +
	       "\\shad0\\p1}" + std::string(shape.drawing);
}

std::string BubbleTextLineText(BubbleBox const &box, size_t index) {
	const ShapeRect area = box.TextArea(index);
	return "{\\an5\\pos(" + Num(area.CentreX()) + "," + Num(area.CentreY()) + ")}";
}

BubbleBox DefaultBubbleBox(int page_width, int page_height, Shape const *shape) {
	BubbleBox box;
	box.shape = shape;
	box.width = std::max(60.0, page_width / 4.0);
	box.height = box.width * 2 / 3;
	// a shape that needs more room than a plain rectangle says so itself
	if (shape) {
		box.width *= shape->width_scale;
		box.height *= shape->height_scale;
	}
	box.x = std::max(0.0, (page_width - box.width) / 2);
	box.y = std::max(0.0, (page_height - box.height) / 2);
	return box;
}

double ScriptUnitsPerPixel(AssFile const &ass, int page_width) {
	if (page_width <= 0) return 1;
	int play_res_x = ass.GetScriptInfoAsInt("PlayResX");
	if (play_res_x <= 0) play_res_x = 384;   // the renderer's own fallback (page_renderer.cpp)
	return double(play_res_x) / page_width;
}

ShapeRect ScriptPage(AssFile const &ass, int page_width, int page_height) {
	const double units = ScriptUnitsPerPixel(ass, page_width);
	return {0, 0, page_width * units, page_height * units};
}

std::optional<BubbleBox> ReadBubble(AssDialogue const &line) {
	BubbleBox box;
	bool drawing = false;
	bool positioned = false;
	for (auto const &block : const_cast<AssDialogue &>(line).ParseTags()) {
		if (block->GetType() == AssBlockType::DRAWING) {
			auto *draw = static_cast<AssDialogueBlockDrawing *>(block.get());
			box.shape = FindShapeByDrawing(draw->GetText());
			drawing = true;
			continue;
		}
		if (block->GetType() != AssBlockType::OVERRIDE) continue;
		for (auto const &tag : static_cast<AssDialogueBlockOverride *>(block.get())->Tags) {
			if (tag.Name == "\\pos" && tag.Params.size() >= 2) {
				box.x = tag.Params[0].Get<double>(0.0);
				box.y = tag.Params[1].Get<double>(0.0);
				positioned = true;
			}
			else if (tag.Name == "\\fscx") box.width = tag.Params[0].Get<double>(100.0);
			else if (tag.Name == "\\fscy") box.height = tag.Params[0].Get<double>(100.0);
		}
	}
	if (!drawing) return std::nullopt;
	if (!positioned) return std::nullopt;
	if (box.width <= 0) box.width = 100;    // no \fscx: the drawing is at its own size
	if (box.height <= 0) box.height = 100;
	return box;
}

bool MoveLine(AssDialogue &line, double dx, double dy) {
	auto blocks = line.ParseTags();
	bool moved = false;
	for (auto const &block : blocks) {
		if (block->GetType() != AssBlockType::OVERRIDE) continue;
		for (auto &tag : static_cast<AssDialogueBlockOverride *>(block.get())->Tags) {
			if (tag.Name != "\\pos" || tag.Params.size() < 2) continue;
			tag.Params[0].Set(tag.Params[0].Get<double>(0.0) + dx);
			tag.Params[1].Set(tag.Params[1].Get<double>(0.0) + dy);
			moved = true;
		}
	}
	if (moved) line.UpdateText(blocks);
	return moved;
}

std::vector<int> RowsOfSerial(AssFile const &ass, Serial serial) {
	std::vector<int> rows;
	int row = 0;
	for (auto const &line : ass.Events) {
		if (auto found = ParseSerial(line.Effect.get()))
			if (found->kind == serial.kind && found->number == serial.number) rows.push_back(row);
		++row;
	}
	return rows;
}


int AddBubble(Document &doc, Shape const &shape, size_t page, BubbleBox const &box) {
	const int serial = NextSerial(doc.Ass());
	// after the last line of that page, so the lines of a page stay together
	int row = doc.LineCount();
	for (int i = 0, count = doc.LineCount(); i < count; ++i)
		if (doc.PageOfLine(i) == page) row = i + 1;

	auto line = std::make_unique<AssDialogue>();
	AssFile &ass = doc.Edit();
	line->Style = ass.Styles.empty() ? std::string("Default") : ass.Styles.front().name;
	line->Layer = 0;
	line->Effect = FormatSerial({SerialKind::Bubble, serial});
	line->Text = BubbleLineText(shape, box);
	const auto slot = PageLayout::SlotOf(page);
	line->Start = slot.start_ms;
	line->End = slot.end_ms;

	AssDialogue *added = line.get();
	auto where = ass.Events.begin();
	std::advance(where, std::clamp(row, 0, int(ass.Events.size())));
	ass.Events.insert(where, *line.release());
	doc.Commit("add bubble", DocumentChange::Kind::LineStructure);
	row = doc.RowOf(added);
	doc.SetSelection({row}, row);
	return row;
}

int AddTextForBubble(Document &doc, int row) {
	AssDialogue const *bubble = row >= 0 ? doc.Line(row) : nullptr;
	if (!bubble) return -1;
	const auto serial = ParseSerial(bubble->Effect.get());
	if (!serial || serial->kind != SerialKind::Bubble) return -1;

	// A shape of more than one box holds a text line in each. The next empty box gets one; when they
	// are all filled, the bubble's first text line is picked instead of adding another.
	const auto box = ReadBubble(*bubble);
	const size_t areas = box ? box->TextAreaCount() : 1;
	const auto existing = RowsOfSerial(doc.Ass(), {SerialKind::Text, serial->number});
	if (existing.size() >= areas) {
		doc.SetSelection({existing.front()}, existing.front());
		return existing.front();
	}
	const size_t index = existing.size();
	auto line = std::make_unique<AssDialogue>();
	line->Style = bubble->Style;
	line->Layer = bubble->Layer + 1;   // the text goes over its bubble
	line->Effect = FormatSerial({SerialKind::Text, serial->number});
	line->Text = box ? BubbleTextLineText(*box, index) : std::string();
	line->Start = int(bubble->Start);
	line->End = int(bubble->End);

	AssDialogue *added = line.get();
	AssFile &ass = doc.Edit();
	auto where = ass.Events.begin();
	// after the bubble, or after the text line it already has, so the boxes keep their order
	const int after = existing.empty() ? row : existing.back();
	std::advance(where, std::clamp(after + 1, 0, int(ass.Events.size())));
	ass.Events.insert(where, *line.release());
	doc.Commit("add text for bubble", DocumentChange::Kind::LineStructure);
	const int text_row = doc.RowOf(added);
	doc.SetSelection({text_row}, text_row);
	return text_row;
}


}
