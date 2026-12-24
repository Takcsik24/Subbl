// Suble core: the open document (script, pages, selection, undo) without any GUI toolkit (wx-free)
#pragma once

#include "ass_io.h"
#include "page_layout.h"
#include "project.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class AssFile;
class AssDialogue;

namespace suble {

struct DocumentChange {
	enum class Kind {
		Everything,       ///< anything may have changed, refresh all
		LineText,         ///< only the text (and other fields) of `rows`; row numbers did not move
		LineStructure,    ///< lines were inserted, removed or reordered
		Styles,
		Selection,
		Pages,            ///< page list, chapters or page sizes
		Saved,            ///< the modified flag changed
	};
	Kind kind = Kind::Everything;
	std::vector<int> rows;
};

/// One open document. Edit through Edit() (or the helpers) and then Commit(); undo and redo restore
/// snapshots taken at commits. Row numbers are positions in the script's dialogue lines (0-based).
class Document {
public:
	using Observer = std::function<void(DocumentChange const&)>;

	Document();
	~Document();
	Document(Document const&) = delete;
	Document &operator=(Document const&) = delete;

	// ---- Content ----
	/// Replace the document with ASS text. Pages are cleared, history is reset.
	bool OpenScript(std::string const& text, std::string &error);
	/// Replace the document with a `.suble` container's contents. History is reset.
	bool OpenProject(std::string const& bytes, std::string &error);
	/// Replace the document with an empty script that has one style and no lines.
	void NewEmpty();
	/// The script as ASS text (what is stored in script.ass).
	std::string ScriptText() const;
	/// Container bytes; marks the document as saved on success.
	std::optional<std::string> SaveProject(std::string &error);

	AssFile const& Ass() const { return *ass_; }
	/// What the ASS reader kept besides the model (needed to write the script back unchanged).
	Preserved const& Keep() const { return keep_; }
	/// Mutable access for edits. Call Commit() afterwards, or the change is not undoable and not announced.
	AssFile &Edit();
	Project &Proj() { return project_; }
	Project const& Proj() const { return project_; }

	// ---- Rows ----
	int LineCount() const;
	AssDialogue *Line(int row) const;   ///< nullptr when out of range
	int RowOf(AssDialogue const* line) const;   ///< -1 when not found

	// ---- Selection ----
	std::vector<int> const& Selection() const { return selection_; }
	int ActiveRow() const { return active_row_; }
	/// Rows outside the document are dropped; the active row is clamped (or -1 when there are no lines).
	void SetSelection(std::vector<int> rows, int active);

	// ---- Undo ----
	/// Record the current state as a new undo step. With a non-empty `coalesce_id`, consecutive commits
	/// with the same id replace each other (typing in the edit box is one step), except right after a save.
	void Commit(std::string description, DocumentChange::Kind kind = DocumentChange::Kind::Everything,
	            std::vector<int> rows = {}, std::string const& coalesce_id = {});
	bool CanUndo() const { return current_ > 0; }
	bool CanRedo() const;
	std::string UndoDescription() const;   ///< what Undo would undo, empty when nothing
	std::string RedoDescription() const;
	void Undo();
	void Redo();
	bool IsModified() const { return static_cast<long long>(current_) != saved_index_; }
	/// How many states the undo stack holds (Aegisub's "Limits/Undo Levels", its default 50; the state a
	/// file opens in is one of them). The oldest are dropped first and values below 2 are raised to 2,
	/// exactly as Aegisub's subs_controller does.
	void SetUndoLevels(size_t levels);
	size_t UndoLevels() const { return undo_levels_; }
	static constexpr size_t kDefaultUndoLevels = 50;

	// ---- Editing helpers (each one commits) ----
	void SetLineText(int row, std::string const& text, std::string const& coalesce_id = {});
	/// Insert a new empty line so it gets row number `row` (0 to LineCount()). It copies style, layer and
	/// slot from the line above, or uses the first style and page 1's slot. With `page` it goes on that
	/// page's slot instead. Returns the new row.
	int InsertLine(int row, std::optional<size_t> page = std::nullopt);
	/// Delete lines (duplicates and out-of-range rows are ignored). The selection moves to a nearby line.
	void DeleteLines(std::vector<int> rows);

	// ---- Pages and slots ----
	/// Append pages; `files` are the embedded image entries they refer to. One undo step.
	void AddPages(std::vector<PageInfo> pages, std::vector<ZipEntry> files);
	/// Remove every page (the image entries stay in the project until it is saved anew). One undo step.
	void ClearPages();
	/// Replace the page list (same count, order and slots; used to switch pages between embedded and linked)
	/// and set the project's image mode. `files` are added or replaced. One undo step.
	void ReplacePages(std::vector<PageInfo> pages, std::vector<ZipEntry> files, bool link_images, std::string description);
	/// New pages are linked (true) or embedded (false). Saved in the project; not an undo step by itself.
	void SetImageMode(bool link_images) { project_.editor.link_images = link_images; }
	bool LinkImages() const { return project_.editor.link_images; }
	/// Remove pages by index. Lines move with their page; lines of a removed page go to the page that
	/// takes its place (the last page when none is left after it). Chapters move the same way.
	void RemovePages(std::vector<size_t> indices);
	/// Gap between stacked pages on the screen, in page pixels (0 to 10000). Saved in the project.
	void SetPageSpacing(int px);
	int PageSpacing() const { return project_.editor.page_spacing; }
	/// Put the lines on a page (their hidden slot changes). One undo step that merges with repeats.
	void SetLinesPage(std::vector<int> const& rows, size_t page);
	/// The embedded image entry of page `index`, nullptr for linked pages or when missing.
	ZipEntry const* FindPageFile(size_t index) const;
	/// Page index of a line from its start time, nullopt if the time is outside every page's slot.
	std::optional<size_t> PageOfLine(int row) const;

	/// Sort the lines as Aegisub's grid sort does (`AssFile::Sort`), over the whole file or over the
	/// rows given, in one undo step. The lines that were selected stay selected wherever they land.
	void SortLines(bool (*comp)(AssDialogue const &, AssDialogue const &), std::vector<int> const &rows = {});
	/// Put a line on a page: start and end become the page's hidden slot. Does not commit.
	void SetLinePage(int row, size_t page);

	// ---- Observers ----
	int Subscribe(Observer observer);   ///< returns an id for Unsubscribe
	void Unsubscribe(int id);

private:
	struct State;
	void Notify(DocumentChange const& change);
	void ResetHistory();
	void Restore(State const& state);
	void RebuildRows() const;

	std::unique_ptr<AssFile> ass_;
	Preserved keep_;
	Project project_;
	std::vector<int> selection_;
	int active_row_ = -1;

	std::vector<State> states_;
	size_t current_ = 0;
	size_t undo_levels_ = kDefaultUndoLevels;
	long long saved_index_ = 0;   ///< -1 when the saved state can no longer be reached

	mutable std::vector<AssDialogue *> rows_;
	mutable bool rows_valid_ = false;

	std::vector<std::pair<int, Observer>> observers_;
	int next_observer_id_ = 1;
};

}
