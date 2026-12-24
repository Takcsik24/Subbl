#include "line_ops.h"

#include "bubble.h"

#include "document.h"

#include "../ass_dialogue.h"
#include "../ass_file.h"

#include <algorithm>
#include <memory>
#include <vector>

#include <boost/algorithm/string/trim.hpp>

namespace suble {

namespace {
std::vector<int> SortedSelection(Document const& doc) {
	std::vector<int> rows;
	for (int r : doc.Selection()) if (r >= 0 && r < doc.LineCount()) rows.push_back(r);
	std::sort(rows.begin(), rows.end());
	rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
	return rows;
}

std::vector<std::string> SplitLines(std::string const& data) {
	std::vector<std::string> out;
	std::string cur;
	auto flush = [&] { if (!cur.empty()) out.push_back(cur); cur.clear(); };
	for (char c : data) {
		if (c == '\r' || c == '\n') flush();
		else cur += c;
	}
	flush();
	return out;
}

// Aegisub get_dialogue(): an ASS line, or else a line whose text is the pasted text.
std::unique_ptr<AssDialogue> GetDialogue(std::string data) {
	boost::trim(data);
	try {
		return std::make_unique<AssDialogue>(data);
	}
	catch (...) {
		auto d = std::make_unique<AssDialogue>();
		d->End = 0;
		d->Text = data;
		return d;
	}
}

bool IsAssDialogueText(std::string const& data) {
	auto first = data.find_first_not_of(" \t\r\n");
	return first != std::string::npos && data.compare(first, 9, "Dialogue:") == 0;
}
}

std::string CopyLines(Document const& doc) {
	std::string out;
	for (int row : SortedSelection(doc)) {
		if (!out.empty()) out += "\r\n";
		out += doc.Line(row)->GetEntryData();
	}
	return out;
}

std::string CutLines(Document &doc) {
	std::string text = CopyLines(doc);
	if (!text.empty()) doc.DeleteLines(doc.Selection());
	return text;
}

namespace {
// Inserts the parsed lines before `row`, selects them (first is active). `slot_from` gives plain-text lines the
// page slot of that line.
bool InsertParsed(Document &doc, std::vector<std::unique_ptr<AssDialogue>> lines, int row) {
	if (lines.empty()) return false;
	auto &events = doc.Edit().Events;
	auto where = events.begin();
	std::advance(where, std::clamp(row, 0, int(events.size())));
	std::vector<AssDialogue *> added;
	for (auto &l : lines) {
		added.push_back(l.get());
		events.insert(where, *l.release());
	}
	// a pasted bubble is a bubble of its own, so it does not land on the number it was copied from
	RenumberAdded(doc.Edit(), added);
	doc.Commit("paste", DocumentChange::Kind::LineStructure);
	std::vector<int> sel;
	for (auto *l : added) sel.push_back(doc.RowOf(l));
	doc.SetSelection(sel, sel.front());
	return true;
}
}

bool PasteLines(Document &doc, std::string const& clipboard) {
	if (clipboard.empty()) return false;
	AssDialogue const* active = doc.ActiveRow() >= 0 ? doc.Line(doc.ActiveRow()) : nullptr;
	std::vector<std::unique_ptr<AssDialogue>> lines;
	for (auto const& data : SplitLines(clipboard)) {
		auto line = GetDialogue(data);
		// A plain text line has no times (Aegisub: 0); in Suble the times are the hidden page slot, so such a
		// line goes on the page of the active line.
		if (line->End == 0 && active && !IsAssDialogueText(data)) {
			line->Start = int(active->Start);
			line->End = int(active->End);
			line->Style = active->Style;
			line->Layer = active->Layer;
		}
		lines.push_back(std::move(line));
	}
	const int row = doc.ActiveRow() >= 0 ? doc.ActiveRow() : doc.LineCount();
	return InsertParsed(doc, std::move(lines), row);
}

bool PasteDialogueLines(Document &doc, std::string const& clipboard) {
	if (!IsAssDialogueText(clipboard)) return false;
	std::vector<std::unique_ptr<AssDialogue>> lines;
	for (auto data : SplitLines(clipboard)) {
		boost::trim(data);
		try { lines.push_back(std::make_unique<AssDialogue>(data)); }
		catch (...) { return false; }
	}
	const int row = doc.ActiveRow() >= 0 ? doc.ActiveRow() : doc.LineCount();
	return InsertParsed(doc, std::move(lines), row);
}

bool PasteOver(Document &doc, std::string const& clipboard, PasteOverFields const& f) {
	if (clipboard.empty() || doc.LineCount() == 0) return false;
	std::vector<int> targets;
	auto sel = SortedSelection(doc);
	if (sel.size() < 2) {
		if (doc.ActiveRow() < 0) return false;
		for (int r = doc.ActiveRow(); r < doc.LineCount(); ++r) targets.push_back(r);
	}
	else targets = sel;

	bool any = false;
	size_t next = 0;
	for (auto const& data : SplitLines(clipboard)) {
		if (next >= targets.size()) break;
		auto n = GetDialogue(data);
		AssDialogue &old = *doc.Line(targets[next++]);
		if (f[kComment]) old.Comment = n->Comment;
		if (f[kLayer]) old.Layer = n->Layer;
		if (f[kPage] && IsAssDialogueText(data)) {
			// the page of the pasted line (from its slot); a plain text line has none
			if (auto page = doc.Proj().Layout().PageAtTime(int(n->Start))) doc.SetLinePage(targets[next - 1], *page);
		}
		if (f[kStyle]) old.Style = n->Style;
		if (f[kActor]) old.Actor = n->Actor;
		if (f[kMarginL]) old.Margin[0] = n->Margin[0];
		if (f[kMarginR]) old.Margin[1] = n->Margin[1];
		if (f[kMarginV]) old.Margin[2] = n->Margin[2];
		if (f[kEffect]) old.Effect = n->Effect;
		if (f[kText]) old.Text = n->Text;
		any = true;
	}
	if (!any) return false;
	doc.Edit();   // rows may keep their numbers, but the lines changed
	doc.Commit("paste", DocumentChange::Kind::Everything);
	return true;
}

bool DuplicateLines(Document &doc) {
	auto rows = SortedSelection(doc);
	if (rows.empty()) return false;
	auto &events = doc.Edit().Events;
	std::vector<AssDialogue *> originals;
	for (int r : rows) originals.push_back(doc.Line(r));

	std::vector<AssDialogue *> added;
	size_t i = 0;
	while (i < rows.size()) {
		size_t j = i;
		while (j + 1 < rows.size() && rows[j + 1] == rows[j] + 1) ++j;
		// the copies go in a block after the last line of this contiguous block
		auto pos = events.iterator_to(*originals[j]);
		++pos;
		for (size_t k = i; k <= j; ++k) {
			auto *copy = new AssDialogue(*originals[k]);
			events.insert(pos, *copy);
			added.push_back(copy);
		}
		i = j + 1;
	}
	RenumberAdded(doc.Edit(), added);   // as with a paste, the copy is a bubble of its own
	doc.Commit("duplicate lines", DocumentChange::Kind::LineStructure);
	std::vector<int> sel;
	for (auto *l : added) sel.push_back(doc.RowOf(l));
	doc.SetSelection(sel, sel.front());
	return true;
}

bool JoinConcatenate(Document &doc) {
	auto rows = SortedSelection(doc);
	if (rows.size() < 2) return false;
	AssDialogue *first = doc.Line(rows.front());
	std::vector<AssDialogue *> others;
	for (size_t i = 1; i < rows.size(); ++i) others.push_back(doc.Line(rows[i]));
	auto &events = doc.Edit().Events;
	for (auto *o : others) {
		first->Text = first->Text.get() + " " + o->Text.get();
		first->End = std::max(first->End, o->End);
		events.erase_and_dispose(events.iterator_to(*o), [](AssDialogue *d) { delete d; });
	}
	doc.Commit("join lines", DocumentChange::Kind::LineStructure);
	const int row = doc.RowOf(first);
	doc.SetSelection({row}, row);
	return true;
}

bool SwapLines(Document &doc) {
	auto rows = SortedSelection(doc);
	if (rows.size() != 2) return false;
	AssDialogue *a = doc.Line(rows[0]);
	AssDialogue *b = doc.Line(rows[1]);
	AssDialogue *active = doc.ActiveRow() >= 0 ? doc.Line(doc.ActiveRow()) : a;
	doc.Edit();
	a->swap_nodes(*b);
	doc.Commit("swap lines", DocumentChange::Kind::LineStructure);
	// like Aegisub the same two lines stay selected and the active line is the same line
	doc.SetSelection({doc.RowOf(a), doc.RowOf(b)}, doc.RowOf(active));
	return true;
}

}
