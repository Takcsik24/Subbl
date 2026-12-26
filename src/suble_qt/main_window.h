// Suble main window: the empty shell with every panel, the menus and the toolbar.
#pragma once
#include <QHash>
#include <QImage>
#include "suble/document.h"
#include "suble/search_replace.h"
#include "suble/shapes.h"
#include "visual_tools.h"
#include "suble/export.h"
#include "suble/page_renderer.h"
#include "warnings_dialog.h"
#include "suble/warnings.h"

#include <QMainWindow>
#include <QPointer>
#include <utility>
#include <vector>
#include <string>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <optional>

class QAction;
class QActionGroup;
class QLabel;
class QMenu;
class QPlainTextEdit;
class QSlider;
class QSplitter;
class QToolBar;
class QListWidget;
class QComboBox;
class QCheckBox;
class QHBoxLayout;
class QSpinBox;
class QToolButton;
class QTableView;
class QCloseEvent;
class QDialog;
class QTimer;

namespace suble_qt {

namespace automation {
class DocumentHost;
class LocalScriptManager;
class Macro;
}
class SearchDialog;
class SelectLinesDialog;

class DocumentModel;
class EditBar;
class EditBox;
class GridDelegate;
class StyleManagerDialog;
class ScreenWidget;

class MainWindow : public QMainWindow {
public:
	explicit MainWindow(QWidget *parent = nullptr);
	~MainWindow() override;

	// Panels, exposed so tests can check the layout.
	QListWidget *pagesPanel() const { return pages_; }
	QToolBar *visualToolsBar() const { return visual_tools_; }
	/// The picture size the last pane sizing aimed for, and the splitter sizes it settled on: a
	/// layout that comes out the wrong shape says so with these.
	QSize LastPaneWanted() const { return last_pane_wanted_; }
	/// What each pass of the last pane sizing measured and set, for a layout that comes out wrong.
	QStringList LastPaneTrace() const { return pane_trace_; }
	QSplitter *topSplitter() const { return top_split_; }
	QSplitter *rightSplitter() const { return right_split_; }
	/// The vector clip's own bar, shown while that tool is on.
	QToolBar *vectorClipBar() const { return clip_bar_; }
	QToolBar *perspectiveBar() const { return persp_bar_; }
	/// What Find Next carries on from, for the tests.
	suble::SearchReplaceEngine &searchEngine() { return search_; }
	/// Find, Find and Replace, Find Next and Select Lines (Aegisub's search and selection tools).
	void ShowSearch(bool with_replace);
	void FindNext();
	void ShowSelectLines();
	/// Hand the picked sub-tool to the vector clip.
	void ApplyClipMode();
	void ApplyPerspSettings();
	void LoadPerspSettings();
	/// The action that stands for one of the vector clip's modes.
	static QString ClipModeAction(VisualTools::ClipMode mode);
	ScreenWidget *screen() const { return screen_; }
	/// Add a bubble of this shape. `where` is a point on a page (from a double-click or the right-click
	/// menu); without one it goes in the middle of the page on the screen.
	void AddBubble(suble::Shape const &shape, std::optional<std::pair<size_t, QPointF>> where = std::nullopt);
	/// Script units to the page pixel for that page (what \pos is written in).
	double ScriptUnits(size_t page) const;
	/// Hand the picked tool to the visual tools and refresh what they draw.
	void ApplyVisualTool();
	void RefreshToolMarks();
	VisualTools &visualTools() { return tools_; }
	/// The row of the bubble under a point on a page, or -1. The topmost one wins.
	int BubbleAt(size_t page, QPointF point) const;
	/// The shape the picker is set to.
	suble::Shape const &CurrentShape() const;
	/// Add or select the text line of the bubble on `row` (the selected line by default).
	void AddTextForBubble(int row = -1);
	/// Renumber every bubble and its text line (one undo step).
	void RenumberBubbles();
	/// What is wrong with the project right now, the text that does not fit its bubble included.
	std::vector<suble::LineWarning> Warnings() const;
	/// Show those warnings before a save or an export, or after a fit (requirements section 11).
	/// The dialog opens only when a line carries tags that have nothing to animate over; the other
	/// warnings stay in the grid's marks. True when it did not open or the person said to carry on.
	bool WarnAbout(WarningsDialog::Moment moment);
	/// Hook the tests replace; the default opens the Warnings dialog.
	std::function<bool(WarningsDialog::Moment moment, std::vector<suble::LineWarning> const &warnings)> ask_warnings;
	/// The marks in the grid follow the warnings; called when the lines change.
	void RefreshWarnings();

	/// Break and shrink text lines so they sit inside their bubbles (requirements section 10).
	/// Without `all` it is the selected lines, with it every text line of the project. One undo step.
	void FitText(bool all);
	/// Show or hide the number boxes over the bubbles.
	void SetShowBubbleNumbers(bool on);
	bool ShowBubbleNumbers() const { return show_bubble_numbers_; }
	/// Moving a bubble moves its text line with it (requirements section 9).
	void SetLinkedMove(bool on);
	bool LinkedMove() const { return linked_move_; }
	/// The number boxes the screen draws, worked out from the bubbles in the script.
	void RefreshBubbleMarks();

	QCheckBox *numbersBox() const { return numbers_box_; }
	QCheckBox *linkedMoveBox() const { return linked_move_box_; }
	QToolButton *addBubbleButton() const { return bubble_button_; }
	QSlider *seekBar() const { return seek_; }
	QComboBox *zoomBox() const { return zoom_box_; }
	QSpinBox *pageSpin() const { return page_spin_; }
	QSpinBox *spacingSpin() const { return spacing_spin_; }
	/// Right-click menu of the pages panel (the caller owns it).
	QMenu *BuildPagesMenu();
	bool RemoveSelectedPages();
	/// Add images the way the Add Image(s) command does: on the first images of a project it asks whether
	/// to embed or link them (through `ask_image_mode`), then adds them in that mode.
	bool AddImagesAsking(QStringList const &paths, QString *error = nullptr);
	/// Set how pages hold their images. With pages present they are converted: to linked, the embedded images
	/// are written into `folder` and removed from the project; to embedded, the files are read into the project.
	bool SetImageMode(bool link, QString const &folder = QString(), QString *error = nullptr);
	void SetWheelActions(int plain, int ctrl, int shift);   ///< Aegisub scroll actions, remembered
	/// Aegisub option "App/Show Toolbar", remembered.
	void SetShowToolbar(bool on);
	void SetToolbarIconSize(int size);
	void SetEditBarIconSize(int size);
	/// Aegisub option "Limits/MRU": how many files a Recent menu holds (0..16).
	static int MruLimit();
	/// True while the linked page images of this project are read from disk (Aegisub's
	/// "App/Auto/Load Linked Files"). Opening a project sets it from the option.
	bool LoadsLinkedImages() const { return load_linked_images_; }
	void SetLoadsLinkedImages(bool on);
	/// Asked when the option is "Ask" and the project being opened links images; true loads them.
	/// The default shows a message box.
	std::function<bool(int count)> ask_load_linked;
	/// Aegisub option "Video/Slider/Show Keyframes": a tick on the page slider for every page. Remembered.
	void SetShowPagesInSlider(bool on);
	/// Aegisub option "Tool/Visual/Autohide": the visual tools only show while the mouse is over the screen.
	void SetVisualToolsAutohide(bool on);
	bool VisualToolsAutohide() const { return visual_autohide_; }
	/// The controls above the edit box, for the tests.
	EditBar *editBar() const { return edit_bar_; }
	/// The box that shows the line as it was, while Show Original is ticked.
	QPlainTextEdit *originalBox() const { return original_box_; }
	/// The delegate that paints the grid, for the tests.
	GridDelegate *gridDelegate() const { return grid_delegate_; }
	/// Right-click menu of the lines in the grid (the caller owns it).
	QMenu *BuildGridMenu();
	/// Right-click menu of the grid's header: which columns to show (the caller owns it).
	QMenu *BuildGridHeaderMenu();
	/// Right-click menu of the screen (the caller owns it).
	QMenu *BuildScreenMenu();
	/// Aegisub's Save PNG snapshot: writes the current page to the folder from the Screenshot save path
	/// option, named <page>_<counter>_<page number>.png. Gives the path it wrote, or an empty string.
	QString SaveSnapshot(bool raw = false, bool subs_only = false);
	/// Aegisub's Copy image to Clipboard; true when there was a page to copy.
	bool CopyImageToClipboard(bool raw = false, bool subs_only = false);
	/// Put the screen into a window of its own, or bring it back (Aegisub video/detach).
	void DetachScreen(bool detach);
	bool ScreenIsDetached() const { return detached_; }
	QDialog *detachedScreen() const { return detached_screen_.data(); }
	QWidget *screenBlock() const { return screen_block_; }   ///< for the tests
	/// Whether the screen is meant to be in a window of its own, which outlives the window itself:
	/// Aegisub's `Video/Detached/Enabled`, which survives closing the video and closing the program.
	bool ScreenDetachWanted() const { return detach_wanted_; }
	/// Ask which language the interface should be in, and offer to restart (Aegisub app/language).
	void ChangeLanguage();
	/// Hooks the tests replace; the defaults ask the person.
	std::function<QString(QStringList const &names, int current)> pick_language;
	std::function<bool(QString const &question)> confirm_restart;
	/// Spell Checker; nullptr when there is no dictionary or nothing is misspelled.
	QDialog *SpellCheck();
	/// The Styling Assistant / Translation Assistant (modeless); the open one is raised.
	QDialog *StylingAssistant();
	QDialog *TranslationAssistant();   ///< nullptr when there is nothing to translate
	/// Scroll the screen to the page of this line.
	void ShowLine(int row);
	/// Write a copy now if there is anything unsaved; gives the path of the copy.
	QString Autosave();
	/// Take the autosave interval from the options again.
	void ApplyAutosaveInterval();
	/// Another window of the same application (Aegisub app/new_window).
	MainWindow *NewWindow();
	/// The log window of this run (Aegisub app/log); the open one is raised.
	QDialog *ShowLog();
	/// Opens a page in the browser; tests replace it.
	std::function<void(QString const &)> open_url;
	/// Aegisub "Subtitle/Grid/Hide Overrides": 0 show, 1 simplify, 2 hide. Remembered.
	void SetTagMode(int mode);
	void SetSoftLineBreak(bool on);   ///< Aegisub "Soft Line Break" option, remembered
	void SetScrollStep(int pixels);   ///< also remembered in the user's settings
	/// Returns true to link, false to embed, nullopt to cancel. The default shows a message box.
	std::function<std::optional<bool>()> ask_image_mode;
	QPlainTextEdit *editBox() const;
	QTableView *grid() const { return grid_; }
	suble::Document &document() { return doc_; }
	QString filePath() const { return path_; }

	// File operations (the menu actions ask for a path and then call these).
	/// `charset` names an encoding from suble::Encodings(); empty reads the file as it is.
	bool OpenFile(QString const &path, QString *error = nullptr, QString const &charset = {});   ///< .suble or ASS text
	bool SaveFile(QString const &path, QString *error = nullptr);   ///< always a .suble project
	/// Export Subtitles: write the document as ASS (with the filters, in order) or TXT, in the given encoding.
	bool ExportFile(QString const &path, suble::ExportFormat format, std::vector<std::string> const &filters,
	                std::string const &encoding, QString *error = nullptr);
	bool NewDocument();
	/// Add image files as pages (embedded in the project), in natural file name order.
	bool OpenImages(QStringList const &paths, QString *error = nullptr);
	/// The files the program was started with, as Aegisub's Project::LoadList takes its command line: the
	/// first subtitle file (a project or an ASS script) is opened, and the images are added as pages, where
	/// Aegisub opens its video. Files that do not exist are passed over; a file that cannot be opened is
	/// reported as File > Open reports it. This is what opens a .suble the shell hands the program.
	void OpenFiles(QStringList const &paths);
	/// True when it is fine to discard the document (unmodified, or the user chose to).
	bool ConfirmDiscard();
	/// Recent files (File > Recent: subtitles/projects, Screen > Recent: images), newest first, at most 16.
	static QStringList RecentFiles(std::string const &type);
	static void RecentAdd(std::string const &type, QString const &path);
	static void RecentRemove(std::string const &type, QString const &path);
	/// Script > Properties: set the changed script info fields (one undo step); true when anything changed.
	bool ApplyScriptProperties(std::vector<std::pair<std::string, std::string>> const &values);
	void ScriptPropertiesDialog();
	/// Subtitle > Styles Manager: shows the (modeless) manager, or raises the open one.
	StyleManagerDialog *StylesManager();
	void RefreshRecentMenus();
	void OpenRecent(std::string const &type, QString const &path);
	QToolBar *mainToolBar() const { return toolbar_; }
	QAction *actionByName(const QString &name) const;

	// ---- Automation ----
	/// The scripts the open file names (Aegisub's c->local_scripts)
	automation::LocalScriptManager &LocalScripts() { return *local_scripts_; }
	QMenu *automationMenu() const { return automation_menu_; }
	/// What a macro sees of this window's document
	std::unique_ptr<automation::DocumentHost> MakeAutomationHost();
	/// Automation > Automation Manager: shows the (modeless) manager, or raises the open one.
	QDialog *AutomationManager();
	/// Run a macro by its command name ("automation/lua/<script>/<macro>"), as Aegisub's cmd::call:
	/// only when its validation function lets it. Returns false when there is no such macro or it
	/// may not run now.
	bool RunMacro(std::string const &name);
	/// Ask each macro entry of a menu whether it may run now, and whether a toggle is on
	void ValidateAutomationMenu(QMenu *menu);

private:
	void RegenerateAutomationMenu();
	automation::Macro *FindMacro(std::string const &name) const;

	QMenu *automation_menu_ = nullptr;
	std::unique_ptr<automation::LocalScriptManager> local_scripts_;
	int global_scripts_listener_ = 0;
	QPointer<QDialog> automation_manager_;
	QString opened_from_;   ///< the file the document came from, the project or an imported script
	QPointer<QDialog> styles_manager_;
	QPointer<QDialog> line_style_editor_;   ///< the editor the edit box's Edit button opens
	QPointer<QDialog> log_window_;
	QPointer<QDialog> styling_assistant_;
	QPointer<QDialog> translation_assistant_;
	QPointer<QDialog> spellcheck_;
	QPointer<QDialog> detached_screen_;
	QWidget *screen_block_ = nullptr;   ///< the screen with its tools, seek bar and zoom box
	QList<int> split_sizes_;            ///< the splitter sizes before the screen was detached
	QList<int> right_sizes_;            ///< and the edit panel's height against the grid's
	bool detached_ = false;
	bool detach_wanted_ = false;        ///< Aegisub's `Video/Detached/Enabled`, kept over sessions
	bool pane_capped_ = false;          ///< the pane could not take the picture area the zoom asked for
	bool fit_overridden_ = false;
	double pane_cap_zoom_ = 0;         ///< the zoom at which the pane first ran out of room       ///< a zoom was asked for that the pane could not take
	QSize detached_view_;               ///< the room the detached window last left the picture
	bool detached_zoom_held_ = false;   ///< a zoom the detached window had no room for is being kept
	/// Put the detached window where it was left, and remember where it is now (Aegisub's
	/// `PersistLocation` on `Video/Detached`, which keeps the place and whether it was maximised).
	void PlaceDetachedScreen(QDialog *window);
	/// Bring the detached window onto its display, the top left corner first (Aegisub PersistLocation).
	void KeepDetachedOnDisplay(QDialog *window);
	/// The display's room, widened by the frame's invisible resizing border, so that placing a window
	/// in its corner puts the window's *visible* edge there, as a maximised window's is.
	QRect DetachedRoom(QDialog *window) const;
	void RememberDetachedScreen(QDialog *window);
	/// Name the detached window after what it shows, as Aegisub names it after the video.
	void UpdateDetachedTitle();
	/// Fit the picture to the detached window, which it fills (Aegisub's "free size" display).
	void FitDetached();
	/// Give the detached window the size the picture wants at this zoom, as Aegisub's free-size
	/// `FitClientSizeToVideo` grows the top-level window to the video instead of sizing a pane.
	void ResizeDetachedTo(double w, double h);
	/// The page the detached window is showing, which stands for Aegisub's one video frame.
	QSize DetachedPageSize() const;
	/// The scale at which that whole page fits the detached window, the shorter side deciding.
	bool FitBindsWidth() const;   ///< which way round the detached window's fit is reckoned
	double DetachedFit() const;
	QTimer *autosave_timer_ = nullptr;
	QMenu *AddMenu(const QString &title);
	QAction *AddAction(QMenu *menu, const QString &name, const QString &text,
	                   const QKeySequence &shortcut = QKeySequence(), bool enabled = false);
	void BuildMenus();
	void BuildToolBar();
	static QSize ToolbarIconSize();   ///< Aegisub's "Toolbar Icon Size" for the main toolbar
	void BuildCentral();
	void WireActions();
	void OnDocumentChanged(suble::DocumentChange const &change);
	void UpdateUi();
	void LoadEditBox();
	void SyncSelectionToDocument();
	void SyncSelectionFromDocument();
	void RefreshPages();
	/// Keep the pages panel exactly as wide as its thumbnails need.
	void FitPagesPanel();
	/// Window zoom (Aegisub SetWindowZoom): the pane takes the size of the picture. Content zoom is kept.
	void ApplyScale(double scale, bool resize_pane, std::optional<QPoint> anchor = std::nullopt, bool squeeze = true);
	// squeeze: like Aegisub the pane may push the edit box and the grid out completely; the default zoom on open keeps them.
	/// Content zoom (Aegisub ZoomAndPan): zooms the picture inside the pane around `anchor`.
	void ZoomContent(int steps, QPoint anchor);
	void ResetContentZoom();
	/// Option "Aligning the widest image to the screen automatically": zoom out so the widest page fits the screen width.
	void FitWidest();
	bool FitWidestOn() const;
	void ShowZoom();   ///< the drop-down shows the window zoom (text and selected item)
	QSize ConfiguredScreenSize() const;   ///< Screen width and height options (pixels at 50% zoom)
	double DefaultZoom() const;
	int ApplyPaneSize(double zoom, bool squeeze);   ///< pane from the options scaled by the zoom; returns its width
	int ApplyPaneSizePx(double w, double h, bool squeeze);
	void KeepAspectRatio(bool from_width);
	void ShowTagMode();   ///< tick the entry of the current tag mode
	/// Change every selected line and commit it under one description, as Aegisub's edit box does.
	void ApplyToSelection(std::function<void(AssDialogue *)> const &change, std::string const &description);
	/// Change the active line alone and commit it (Aegisub's edit/revert, edit/clear and the like).
	void ApplyToActiveLine(std::function<void(AssDialogue *)> const &change, std::string const &description);
	/// Open the Styles Manager's editor on the style of the line being edited.
	void EditLineStyle();
	/// Aegisub grid/line/next/create: go to the next line, creating one after the last.
	void NextLineCreate();
	/// The text cursor in the edit box, as byte offsets into the line's text (what the tag code counts in).
	std::pair<int, int> EditBoxSelection() const;
	/// Put the cursor back where a tag edit left it (Aegisub shifts the selection by the same amount).
	void SetEditBoxSelection(int start, int end);
	/// The colour buttons (Aegisub show_color_picker): pick a colour and set \c, \2c, \3c or \4c.
	void PickTagColour(int which);
	/// The font button (Aegisub edit/font): set \fn, \fs, \b, \i and \u from a font dialog.
	void PickTagFont();
	/// Show Original: the box over the edit box and the buttons under it (Aegisub DoOnSplit).
	void SetShowOriginal(bool on);
	void ApplyInterfaceStyle();          ///< the grid and edit box fonts, and the grid's focus on click
	void ApplyGridColours();             ///< the grid in Aegisub's colours
	void ApplyGridColumns();             ///< widths from the content, empty columns away, as Aegisub does
	void ApplyVisualToolsVisibility();   ///< hides the visual tools when the autohide option asks for it
	void ApplySliderTicks();             ///< a tick per page on the slider, when the option is on
	/// Folder the Screenshot save path option points at, with Aegisub's fallbacks.
	QString ScreenshotFolder() const;
	/// Aegisub's backup on open (subs_controller.cpp): a copy of the file as it was, named
	/// <name>.ORIGINAL.suble, in the Automatic Backup folder. Does nothing when the option is off.
	void BackupOnOpen(QString const &path);
	/// Decide from the option whether this project's linked images are read; asks when it says Ask.
	void DecideLoadLinked();
	void OpenUrl(QString const &url);
	void OpenWithCharset();
	void OpenAutosaved();
	void StartAutosave();
	void ApplyDefaultZoom();
	void SetPanelCurrent(int row);
	void UpdateLineControls();
	void RefreshOverlay(std::vector<int> const &rows = {});
	void FollowSelection();
	void OpenImagesDialog();
	void OpenOptions();
	void ChangeImageModeFromMenu(bool link);
	QString NewEntryName(QString const &safe_name, std::vector<suble::ZipEntry> const &pending, size_t &counter) const;
	void OpenDialog();
	void SaveDialog(bool force_ask);
	void ExportDialogRun();
	void closeEvent(QCloseEvent *event) override;
	bool eventFilter(QObject *watched, QEvent *event) override;
	void showEvent(QShowEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	/// Give the empty screen the size from the options again (the splitters stretch when the window resizes).
	void PinPaneSize();

	suble::Document doc_;
	QString path_;
	bool syncing_ = false;
	suble::PageRenderer renderer_;
	QHash<QString, QImage> image_cache_;   ///< decoded page images by embedded name

	QListWidget *pages_ = nullptr;
	QToolBar *toolbar_ = nullptr;
	QToolBar *visual_tools_ = nullptr;
	QToolBar *clip_bar_ = nullptr;
	QToolBar *persp_bar_ = nullptr;
	suble::SearchReplaceEngine search_;   ///< what Find Next carries on from
	SearchDialog *find_dialog_ = nullptr;      ///< the one open, so it is raised rather than remade
	SearchDialog *replace_dialog_ = nullptr;
	SelectLinesDialog *select_dialog_ = nullptr;
	int persp_org_ = 0;   ///< the perspective tool's \org mode, in the fork's bits
	QSize last_pane_wanted_;
	QSize pane_target_;   ///< the size the pane was last asked for, before the window's room cut it
	bool resizing_pane_ = false;   ///< a pane sizing is already on its way after a row reflowed
	QStringList pane_trace_;
	QActionGroup *clip_group_ = nullptr;
	ScreenWidget *screen_ = nullptr;
	QSlider *seek_ = nullptr;
	QComboBox *zoom_box_ = nullptr;
	std::vector<std::pair<QMenu *, std::string>> recent_menus_;
	QActionGroup *tags_group_ = nullptr;   ///< Show / Simplify / Hide Tags (radio)
	QActionGroup *visual_group_ = nullptr;   ///< the visual tools, as a radio group
	VisualTools tools_{doc_};
	QActionGroup *zoom_group_ = nullptr;   ///< the Set Zoom entries (radio)
	QSpinBox *page_spin_ = nullptr;
	QSpinBox *spacing_spin_ = nullptr;
	QSplitter *top_split_ = nullptr;
	int missing_images_ = 0;   ///< linked images that could not be read
	bool load_linked_images_ = true;   ///< false while the project's linked images are left unread
	bool saving_every_change_ = false; ///< guard: the save of "Autosave after every change" notifies too
	QStringList last_sources_;   ///< embedded names of the pages shown last time
	EditBox *edit_box_ = nullptr;
	double window_scale_ = 1.0;    ///< what the zoom drop-down shows (12.5%..1000%)
	double pane_zoom_ = 0.5;       ///< the zoom the pane size was computed for
	bool adjusting_pane_ = false;
	bool shown_before_ = false;
	bool pin_pane_ = true;   ///< until the person drags a splitter: the empty screen keeps the configured size
	bool fit_active_ = true;       ///< false after a manual Ctrl+wheel zoom, until Reset Screen Pan
	bool fitting_ = false;
	GridDelegate *grid_delegate_ = nullptr;
	EditBar *edit_bar_ = nullptr;
	QPlainTextEdit *original_box_ = nullptr;
	QToolButton *bubble_button_ = nullptr;   ///< Add bubble, with the shape picker on its menu
	QWidget *bubble_extras_ = nullptr;       ///< Numbers, Linked move and Renumber, moved as one
	QHBoxLayout *bubble_main_row_ = nullptr;
	QHBoxLayout *bubble_extra_row_ = nullptr;
	QCheckBox *numbers_box_ = nullptr;
	QCheckBox *linked_move_box_ = nullptr;
	bool show_bubble_numbers_ = true;
	bool linked_move_ = true;
	/// Measures the text against the bubbles for the warnings; built again when the styles change.
	mutable std::unique_ptr<suble::FitCheck> fit_check_;
	std::optional<std::pair<size_t, QPointF>> menu_point_;   ///< where the screen was right-clicked
	// Aegisub's InitialLineState: the text the active line had when it was picked
	std::string initial_text_;
	int initial_line_id_ = 0;
	bool visual_autohide_ = false;   ///< Aegisub "Tool/Visual/Autohide"
	bool screen_hovered_ = false;
	int snapshot_count_ = 1;         ///< Aegisub counts the snapshots of one run from 1
	double content_zoom_ = 1.0;    ///< Ctrl+wheel zoom inside the pane (12.5%..1000%), reset by Reset Screen Pan
	QTableView *grid_ = nullptr;
	DocumentModel *model_ = nullptr;

	QSplitter *right_split_ = nullptr;
	QHash<QString, QAction *> actions_;
};

}
