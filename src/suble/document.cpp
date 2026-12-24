#include "document.h"

#include "ass_dialogue.h"
#include "ass_file.h"
#include "ass_style.h"

#include <algorithm>
#include <iterator>
#include <set>

namespace suble {

namespace {

const char *kEmptyScript =
	"[Script Info]\n"
	"ScriptType: v4.00+\n"
	"PlayResX: 800\n"
	"PlayResY: 1200\n"
	"WrapStyle: 0\n"
	"ScaledBorderAndShadow: yes\n"
	"\n"
	"[V4+ Styles]\n"
	"Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
	"Style: Default,Arial,40,&H00000000,&H000000FF,&H00FFFFFF,&H00000000,0,0,0,0,100,100,0,0,1,0,0,5,0,0,0,1\n"
	"\n"
	"[Events]\n"
	"Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
}

struct Document::State {
	std::unique_ptr<AssFile> ass;
	std::vector<PageInfo> pages;
	std::vector<Chapter> chapters;
	int page_spacing = 20;
	bool link_images = false;
	std::vector<int> selection;
	int active_row = -1;
	std::string description;
	std::string coalesce_id;
	DocumentChange::Kind kind = DocumentChange::Kind::Everything;
	std::vector<int> rows;
};

Document::Document() {
	std::string error;
	ass_ = std::make_unique<AssFile>();
	OpenScript(kEmptyScript, error);
}

Document::~Document() = default;

void Document::Notify(DocumentChange const& change) {
	auto copy = observers_;   // observers may unsubscribe while being notified
	for (auto const& entry : copy) entry.second(change);
}

void Document::ResetHistory() {
	states_.clear();
	State first;
	first.ass = std::make_unique<AssFile>(*ass_);
	first.pages = project_.pages;
	first.chapters = project_.chapters;
	first.page_spacing = project_.editor.page_spacing;
	first.link_images = project_.editor.link_images;
	first.selection = selection_;
	first.active_row = active_row_;
	states_.push_back(std::move(first));
	current_ = 0;
	saved_index_ = 0;
	rows_valid_ = false;
}

bool Document::OpenScript(std::string const& text, std::string &error) {
	auto ass = std::make_unique<AssFile>();
	Preserved keep;
	if (!ParseScript(text, *ass, keep, error)) return false;
	ass_ = std::move(ass);
	keep_ = std::move(keep);
	project_ = Project{};
	selection_.clear();
	active_row_ = ass_->Events.empty() ? -1 : 0;
	if (active_row_ == 0) selection_ = {0};
	ResetHistory();
	Notify({DocumentChange::Kind::Everything, {}});
	return true;
}

bool Document::OpenProject(std::string const& bytes, std::string &error) {
	auto loaded = LoadProject(bytes, error);
	if (!loaded) return false;
	auto ass = std::make_unique<AssFile>();
	Preserved keep;
	if (!ParseScript(loaded->script, *ass, keep, error)) return false;
	ass_ = std::move(ass);
	keep_ = std::move(keep);
	loaded->script.clear();
	project_ = std::move(*loaded);
	int count = int(ass_->Events.size());
	active_row_ = count == 0 ? -1 : std::clamp(project_.editor.selected_line, 0, count - 1);
	selection_.clear();
	if (active_row_ >= 0) selection_ = {active_row_};
	ResetHistory();
	Notify({DocumentChange::Kind::Everything, {}});
	return true;
}

void Document::NewEmpty() {
	std::string error;
	OpenScript(kEmptyScript, error);
}

std::string Document::ScriptText() const { return WriteScript(*ass_, keep_); }

std::optional<std::string> Document::SaveProject(std::string &error) {
	Project copy = project_;
	copy.script = ScriptText();
	copy.editor.selected_line = active_row_;
	// Images of removed pages stay in memory for undo but are not written.
	std::set<std::string> used;
	for (auto const& page : copy.pages) if (page.embedded) used.insert(page.source);
	copy.files.erase(std::remove_if(copy.files.begin(), copy.files.end(), [&](ZipEntry const& f) {
		return f.name.rfind("pages/", 0) == 0 && !used.count(f.name);
	}), copy.files.end());
	auto bytes = suble::SaveProject(copy, error);
	if (bytes) {
		saved_index_ = (long long)current_;
		Notify({DocumentChange::Kind::Saved, {}});
	}
	return bytes;
}

AssFile &Document::Edit() {
	rows_valid_ = false;
	return *ass_;
}

void Document::RebuildRows() const {
	rows_.clear();
	rows_.reserve(ass_->Events.size());
	for (auto &line : ass_->Events) rows_.push_back(&line);
	rows_valid_ = true;
}

int Document::LineCount() const {
	if (!rows_valid_) RebuildRows();
	return int(rows_.size());
}

AssDialogue *Document::Line(int row) const {
	if (!rows_valid_) RebuildRows();
	return row >= 0 && size_t(row) < rows_.size() ? rows_[row] : nullptr;
}

int Document::RowOf(AssDialogue const* line) const {
	if (!rows_valid_) RebuildRows();
	for (size_t i = 0; i < rows_.size(); ++i)
		if (rows_[i] == line) return int(i);
	return -1;
}

void Document::SetSelection(std::vector<int> rows, int active) {
	int count = LineCount();
	rows.erase(std::remove_if(rows.begin(), rows.end(), [&](int r) { return r < 0 || r >= count; }), rows.end());
	std::sort(rows.begin(), rows.end());
	rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
	active = count == 0 ? -1 : std::clamp(active, 0, count - 1);
	if (rows == selection_ && active == active_row_) return;
	selection_ = std::move(rows);
	active_row_ = active;
	// Like Aegisub's SubsController: the newest undo entry follows the selection, so undo restores the
	// selection that was current while that state was current.
	if (current_ < states_.size()) {
		states_[current_].selection = selection_;
		states_[current_].active_row = active_row_;
	}
	Notify({DocumentChange::Kind::Selection, {}});
}

void Document::Commit(std::string description, DocumentChange::Kind kind, std::vector<int> rows, std::string const& coalesce_id) {
	rows_valid_ = false;
	const bool was_modified = IsModified();

	// A new commit ends the redo branch
	if (current_ + 1 < states_.size()) {
		states_.resize(current_ + 1);
		if (saved_index_ > (long long)current_) saved_index_ = -1;
	}

	State state;
	state.ass = std::make_unique<AssFile>(*ass_);
	state.pages = project_.pages;
	state.chapters = project_.chapters;
	state.page_spacing = project_.editor.page_spacing;
	state.link_images = project_.editor.link_images;
	state.selection = selection_;
	state.active_row = active_row_;
	state.coalesce_id = coalesce_id;
	state.kind = kind;
	state.rows = rows;

	if (!coalesce_id.empty() && current_ > 0 && (long long)current_ != saved_index_ && states_[current_].coalesce_id == coalesce_id) {
		state.description = states_[current_].description;
		if (kind == DocumentChange::Kind::LineText) {
			// keep the union of the touched rows
			std::set<int> all(states_[current_].rows.begin(), states_[current_].rows.end());
			all.insert(rows.begin(), rows.end());
			state.rows.assign(all.begin(), all.end());
		}
		states_[current_] = std::move(state);
	}
	else {
		state.description = std::move(description);
		states_.push_back(std::move(state));
		++current_;
		// Aegisub subs_controller.cpp: the stack holds max(Limits/Undo Levels, 2) states, oldest dropped.
		while (states_.size() > undo_levels_) {
			states_.erase(states_.begin());
			--current_;
			if (saved_index_ >= 0) --saved_index_;
		}
	}

	Notify({kind, rows});
	if (was_modified != IsModified()) Notify({DocumentChange::Kind::Saved, {}});
}

bool Document::CanRedo() const { return current_ + 1 < states_.size(); }

void Document::SetUndoLevels(size_t levels) {
	undo_levels_ = std::max<size_t>(2, levels);
	while (states_.size() > undo_levels_ && current_ > 0) {
		states_.erase(states_.begin());
		--current_;
		if (saved_index_ >= 0) --saved_index_;
	}
}

std::string Document::UndoDescription() const { return CanUndo() ? states_[current_].description : std::string(); }
std::string Document::RedoDescription() const { return CanRedo() ? states_[current_ + 1].description : std::string(); }

void Document::Restore(State const& state) {
	ass_ = std::make_unique<AssFile>(*state.ass);
	project_.pages = state.pages;
	project_.chapters = state.chapters;
	project_.editor.page_spacing = state.page_spacing;
	project_.editor.link_images = state.link_images;
	rows_valid_ = false;
	selection_.clear();
	int count = LineCount();
	for (int r : state.selection)
		if (r >= 0 && r < count) selection_.push_back(r);
	active_row_ = count == 0 ? -1 : std::clamp(state.active_row, 0, count - 1);
}

void Document::Undo() {
	if (!CanUndo()) return;
	const bool was_modified = IsModified();
	State const& undone = states_[current_];
	DocumentChange change{undone.kind, undone.rows};
	--current_;
	Restore(states_[current_]);
	Notify(change);
	if (was_modified != IsModified()) Notify({DocumentChange::Kind::Saved, {}});
}

void Document::Redo() {
	if (!CanRedo()) return;
	const bool was_modified = IsModified();
	++current_;
	State const& redone = states_[current_];
	DocumentChange change{redone.kind, redone.rows};
	Restore(redone);
	Notify(change);
	if (was_modified != IsModified()) Notify({DocumentChange::Kind::Saved, {}});
}

void Document::SetLineText(int row, std::string const& text, std::string const& coalesce_id) {
	AssDialogue *line = Line(row);
	if (!line) return;
	line->Text = text;
	Commit("edit text", DocumentChange::Kind::LineText, {row}, coalesce_id);
}

int Document::InsertLine(int row, std::optional<size_t> page) {
	int count = LineCount();
	row = std::clamp(row, 0, count);
	AssDialogue const* above = row > 0 ? Line(row - 1) : nullptr;

	auto line = std::make_unique<AssDialogue>();
	if (above) {
		line->Style = above->Style;
		line->Layer = above->Layer;
		line->Start = int(above->Start);
		line->End = int(above->End);
	}
	else {
		line->Style = ass_->Styles.empty() ? std::string("Default") : ass_->Styles.front().name;
		auto slot = PageLayout::SlotOf(0);
		line->Start = slot.start_ms;
		line->End = slot.end_ms;
	}
	if (page) {
		auto slot = PageLayout::SlotOf(*page);
		line->Start = slot.start_ms;
		line->End = slot.end_ms;
	}
	line->Text = std::string();

	auto &events = Edit().Events;
	auto it = events.begin();
	std::advance(it, row);
	events.insert(it, *line.release());

	selection_ = {row};
	active_row_ = row;
	Commit("insert line", DocumentChange::Kind::LineStructure);
	return row;
}

void Document::DeleteLines(std::vector<int> rows) {
	int count = LineCount();
	rows.erase(std::remove_if(rows.begin(), rows.end(), [&](int r) { return r < 0 || r >= count; }), rows.end());
	std::sort(rows.begin(), rows.end());
	rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
	if (rows.empty()) return;

	std::vector<AssDialogue *> doomed;
	for (int r : rows) doomed.push_back(Line(r));
	auto &events = Edit().Events;
	for (AssDialogue *line : doomed)
		events.erase_and_dispose(events.iterator_to(*line), [](AssDialogue *d) { delete d; });

	int remaining = int(events.size());
	int next = rows.front();
	selection_.clear();
	if (remaining == 0) active_row_ = -1;
	else {
		active_row_ = std::clamp(next, 0, remaining - 1);
		selection_ = {active_row_};
	}
	Commit("delete lines", DocumentChange::Kind::LineStructure);
}

std::optional<size_t> Document::PageOfLine(int row) const {
	AssDialogue const* line = Line(row);
	if (!line) return std::nullopt;
	return project_.Layout().PageAtTime(int(line->Start));
}

void Document::AddPages(std::vector<PageInfo> pages, std::vector<ZipEntry> files) {
	if (pages.empty()) return;
	for (auto &f : files) project_.files.push_back(std::move(f));
	for (auto &p : pages) project_.pages.push_back(std::move(p));
	Commit("add pages", DocumentChange::Kind::Pages);
}

void Document::ClearPages() {
	if (project_.pages.empty()) return;
	project_.pages.clear();
	project_.chapters.clear();
	Commit("close images", DocumentChange::Kind::Pages);
}

void Document::ReplacePages(std::vector<PageInfo> pages, std::vector<ZipEntry> files, bool link_images, std::string description) {
	for (auto &f : files) {
		auto it = std::find_if(project_.files.begin(), project_.files.end(), [&](ZipEntry const& e) { return e.name == f.name; });
		if (it != project_.files.end()) *it = std::move(f);
		else project_.files.push_back(std::move(f));
	}
	project_.pages = std::move(pages);
	project_.editor.link_images = link_images;
	Commit(std::move(description), DocumentChange::Kind::Pages);
}

void Document::SetPageSpacing(int px) {
	px = std::max(0, std::min(px, 10000));
	if (px == project_.editor.page_spacing) return;
	project_.editor.page_spacing = px;
	Commit("page spacing", DocumentChange::Kind::Pages, {}, "page spacing");
}

void Document::SetLinesPage(std::vector<int> const& rows, size_t page) {
	bool any = false;
	for (int row : rows) {
		if (!Line(row)) continue;
		SetLinePage(row, page);
		any = true;
	}
	if (!any) return;
	Edit();
	Commit("set page", DocumentChange::Kind::LineText, rows, "set page");
}

void Document::RemovePages(std::vector<size_t> indices) {
	const size_t count = project_.pages.size();
	indices.erase(std::remove_if(indices.begin(), indices.end(), [&](size_t i) { return i >= count; }), indices.end());
	std::sort(indices.begin(), indices.end());
	indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
	if (indices.empty()) return;
	std::vector<bool> gone(count, false);
	for (size_t i : indices) gone[i] = true;
	// kept_before[i] = how many pages before i stay
	std::vector<size_t> kept_before(count + 1, 0);
	for (size_t i = 0; i < count; ++i) kept_before[i + 1] = kept_before[i] + (gone[i] ? 0 : 1);
	const size_t kept = kept_before[count];

	// Lines follow their page; lines of a removed page move to the page that takes its place.
	const int lines = LineCount();
	std::vector<std::optional<size_t>> new_page(static_cast<size_t>(lines));
	for (int row = 0; row < lines; ++row) {
		auto page = PageOfLine(row);
		if (!page || kept == 0) continue;
		new_page[size_t(row)] = std::min(kept_before[*page], kept - 1);
	}
	for (int row = 0; row < lines; ++row)
		if (new_page[size_t(row)]) SetLinePage(row, *new_page[size_t(row)]);
	Edit();

	std::vector<PageInfo> pages;
	for (size_t i = 0; i < count; ++i) if (!gone[i]) pages.push_back(project_.pages[i]);
	project_.pages = std::move(pages);
	std::vector<Chapter> chapters;
	for (auto c : project_.chapters) {
		if (kept == 0 || c.page >= int(count)) continue;
		c.page = int(std::min(kept_before[size_t(c.page)], kept - 1));
		chapters.push_back(std::move(c));
	}
	project_.chapters = std::move(chapters);
	Commit("remove pages", DocumentChange::Kind::Everything);
}

ZipEntry const* Document::FindPageFile(size_t index) const {
	if (index >= project_.pages.size()) return nullptr;
	PageInfo const& p = project_.pages[index];
	return p.embedded ? project_.FindFile(p.source) : nullptr;
}

void Document::SortLines(bool (*comp)(AssDialogue const &, AssDialogue const &),
                         std::vector<int> const &rows) {
	if (LineCount() == 0) return;
	std::set<AssDialogue *> limit;
	for (int row : rows)
		if (AssDialogue *line = Line(row)) limit.insert(line);
	if (!rows.empty() && limit.size() < 2) return;   // nothing to put in order

	// the lines move, so what is selected is remembered by the lines themselves, not by row
	std::vector<AssDialogue *> selected;
	for (int row : selection_)
		if (AssDialogue *line = Line(row)) selected.push_back(line);
	AssDialogue *active = ActiveRow() >= 0 ? Line(ActiveRow()) : nullptr;

	Edit().Sort(comp, limit);
	Commit("sort", DocumentChange::Kind::LineStructure);

	std::vector<int> rows_again;
	for (AssDialogue *line : selected) {
		const int row = RowOf(line);
		if (row >= 0) rows_again.push_back(row);
	}
	std::sort(rows_again.begin(), rows_again.end());
	const int active_row = active ? RowOf(active) : -1;
	if (!rows_again.empty()) SetSelection(rows_again, active_row >= 0 ? active_row : rows_again.front());
}

void Document::SetLinePage(int row, size_t page) {
	AssDialogue *line = Line(row);
	if (!line) return;
	auto slot = PageLayout::SlotOf(page);
	line->Start = slot.start_ms;
	line->End = slot.end_ms;
}

int Document::Subscribe(Observer observer) {
	int id = next_observer_id_++;
	observers_.emplace_back(id, std::move(observer));
	return id;
}

void Document::Unsubscribe(int id) {
	observers_.erase(std::remove_if(observers_.begin(), observers_.end(), [&](auto const& e) { return e.first == id; }), observers_.end());
}

}
