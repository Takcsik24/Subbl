#include "tag_edit.h"

#include "document.h"

#include "../ass_dialogue.h"
#include "../ass_file.h"
#include "../ass_style.h"

#include <algorithm>
#include <cassert>

#include <libaegisub/format.h>
#include <libaegisub/string.h>

namespace subbl {
namespace {

/// Aegisub's parsed_line::get_value, one function per parameter type we need.
template<typename T>
T ValueOf(ParsedLine const &parsed, int blockn, T initial, std::string const &name, std::string const &alt) {
	if (AssOverrideTag const *tag = parsed.FindTag(blockn, name, alt))
		return tag->Params[0].Get<T>(initial);
	return initial;
}

}

ParsedLine::ParsedLine(AssDialogue *line) : line(line), blocks(line->ParseTags()) {}
ParsedLine::~ParsedLine() = default;

AssOverrideTag const *ParsedLine::FindTag(int blockn, std::string const &name, std::string const &alt) const {
	for (int i = std::min<int>(blockn, int(blocks.size()) - 1); i >= 0; --i) {
		AssDialogueBlock *block = blocks[size_t(i)].get();
		if (block->GetType() != AssBlockType::OVERRIDE) continue;
		auto *ovr = static_cast<AssDialogueBlockOverride *>(block);
		for (auto tag = ovr->Tags.rbegin(); tag != ovr->Tags.rend(); ++tag)
			if (tag->Name == name || (!alt.empty() && tag->Name == alt))
				return &*tag;
	}
	return nullptr;
}

int ParsedLine::GetInt(int blockn, int initial, std::string const &name, std::string const &alt) const {
	return ValueOf(*this, blockn, initial, name, alt);
}

bool ParsedLine::GetBool(int blockn, bool initial, std::string const &name, std::string const &alt) const {
	return ValueOf(*this, blockn, initial, name, alt);
}

double ParsedLine::GetDouble(int blockn, double initial, std::string const &name, std::string const &alt) const {
	return ValueOf(*this, blockn, initial, name, alt);
}

std::string ParsedLine::GetString(int blockn, std::string const &initial, std::string const &name,
                                  std::string const &alt) const {
	return ValueOf(*this, blockn, initial, name, alt);
}

agi::Color ParsedLine::GetColor(int blockn, agi::Color initial, std::string const &name,
                                std::string const &alt) const {
	return ValueOf(*this, blockn, initial, name, alt);
}

int ParsedLine::BlockAtPos(int pos) const {
	auto const &text = line->Text.get();
	int n = 0;
	int max = int(text.size()) - 1;
	bool in_block = false;

	for (int i = 0; i <= max; ++i) {
		if (text[size_t(i)] == '{') {
			if (!in_block && i > 0 && pos >= 0) ++n;
			in_block = true;
		}
		else if (text[size_t(i)] == '}' && in_block) {
			in_block = false;
			if (pos > 0 && (i + 1 == max || text[size_t(i) + 1] != '{')) n++;
		}
		else if (!in_block) {
			if (--pos == 0) return n + (i < max && text[size_t(i) + 1] == '{');
		}
	}

	return n - in_block;
}

int ParsedLine::SetTag(std::string const &tag, std::string const &value, int norm_pos, int orig_pos) {
	int blockn = BlockAtPos(norm_pos);

	AssDialogueBlockPlain *plain = nullptr;
	AssDialogueBlockOverride *ovr = nullptr;
	while (blockn >= 0 && !plain && !ovr) {
		AssDialogueBlock *block = blocks[size_t(blockn)].get();
		switch (block->GetType()) {
		case AssBlockType::PLAIN:
			plain = static_cast<AssDialogueBlockPlain *>(block);
			break;
		case AssBlockType::DRAWING:
			--blockn;
			break;
		case AssBlockType::COMMENT:
			--blockn;
			orig_pos = int(line->Text.get().rfind('{', size_t(orig_pos)));
			break;
		case AssBlockType::OVERRIDE:
			ovr = static_cast<AssDialogueBlockOverride *>(block);
			break;
		}
	}

	// Nothing to hang the tag on, so it goes at the start of the line (Aegisub does the same)
	if (blockn < 0) orig_pos = 0;

	std::string insert(tag + value);
	int shift = int(insert.size());
	if (plain || blockn < 0) {
		std::string_view text = line->Text.get();
		line->Text = agi::Str(text.substr(0, size_t(orig_pos)), "{", insert, "}", text.substr(size_t(orig_pos)));
		shift += 2;
		blocks = line->ParseTags();
	}
	else if (ovr) {
		std::string alt;
		if (tag == "\\c") alt = "\\1c";
		// Remove old of same
		bool found = false;
		for (size_t i = 0; i < ovr->Tags.size(); i++) {
			std::string const &name = ovr->Tags[i].Name;
			if (tag == name || alt == name) {
				shift -= int(static_cast<std::string>(ovr->Tags[i]).size());
				if (found) {
					ovr->Tags.erase(ovr->Tags.begin() + ptrdiff_t(i));
					i--;
				}
				else {
					ovr->Tags[i].Params[0].Set(value);
					found = true;
				}
			}
		}
		if (!found) ovr->AddTag(insert);

		line->UpdateText(blocks);
	}
	else
		assert(false);

	return shift;
}

int NormalizePos(std::string const &text, int pos) {
	int plain_len = 0;
	bool in_block = false;

	for (int i = 0, max = int(text.size()) - 1; i < pos && i <= max; ++i) {
		if (text[size_t(i)] == '{') in_block = true;
		if (!in_block) ++plain_len;
		if (text[size_t(i)] == '}' && in_block) in_block = false;
	}

	return plain_len;
}

AssStyle StyleOfLine(Document const &doc, AssDialogue const *line) {
	if (line)
		if (AssStyle const *style = const_cast<AssFile &>(doc.Ass()).GetStyle(line->Style))
			return *style;
	return AssStyle();
}

int UpdateLines(Document &doc, std::string const &description, int sel_start, int sel_end,
                std::function<int(AssDialogue *, int, int, int, int)> const &change) {
	const int active_row = doc.ActiveRow();
	AssDialogue *active_line = active_row >= 0 ? doc.Line(active_row) : nullptr;
	if (!active_line) return 0;

	const int norm_sel_start = NormalizePos(active_line->Text, sel_start);
	const int norm_sel_end = NormalizePos(active_line->Text, sel_end);
	int active_sel_shift = 0;

	std::vector<int> rows = doc.Selection();
	if (rows.empty()) rows.push_back(active_row);
	doc.Edit();   // the lines are changed in place below

	for (int row : rows) {
		AssDialogue *line = doc.Line(row);
		if (!line) continue;
		const int shift = change(line, sel_start, sel_end, norm_sel_start, norm_sel_end);
		if (line == active_line) active_sel_shift = shift;
	}

	doc.Commit(description, DocumentChange::Kind::LineText, rows);
	return active_sel_shift;
}

int ToggleOverrideTag(Document &doc, bool AssStyle::*field, std::string const &tag,
                      std::string const &description, int sel_start, int sel_end) {
	return UpdateLines(doc, description, sel_start, sel_end,
	                   [&](AssDialogue *line, int start, int end, int norm_start, int norm_end) {
		bool state = StyleOfLine(doc, line).*field;

		ParsedLine parsed(line);
		const int blockn = parsed.BlockAtPos(norm_start);

		state = parsed.GetBool(blockn, state, tag);

		const int shift = parsed.SetTag(tag, state ? "0" : "1", norm_start, start);
		if (start != end) parsed.SetTag(tag, state ? "1" : "0", norm_end, end + shift);
		return shift;
	});
}

}
