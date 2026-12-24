// Options window (Aegisub layout: a list of pages on the left), in Aegisub's page order without the
// audio pages: General, Screen (Aegisub's Video page), Interface and Backup. What each page keeps and
// drops of Aegisub's own is in requirements section 13.
#pragma once
#include "theme.h"

#include <QColor>
#include <QDialog>
#include <QFont>
#include <QHash>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QDoubleSpinBox;

namespace suble_qt {

class OptionsDialog : public QDialog {
public:
	explicit OptionsDialog(int scroll_step, bool soft_line_break = false, QWidget *parent = nullptr);
	bool SoftLineBreak() const;
	/// Aegisub option "Video/Default Zoom": index into 12.5%, 25%, ... 300% (Aegisub default 7 = 100%; Suble uses 3 = 50%).
	void SetDefaultZoomIndex(int index);
	int DefaultZoomIndex() const;
	QComboBox *defaultZoomBox() const { return zoom_; }
	/// Aegisub options "Video/Scroll Action", "Ctrl Scroll Action", "Shift Scroll Action" (0 plain, 1 Ctrl, 2 Shift).
	void SetWheelAction(int which, int action);
	int WheelAction(int which) const;
	QComboBox *wheelBox(int which) const { return wheel_[which]; }
	/// Size of the screen pane in pixels at 50% zoom (Aegisub's 50% video is 960x540 for 1080p). The pane keeps
	/// this aspect ratio when the zoom or the pane size changes; Reset Screen Pan returns to these values.
	void SetScreenSize(int width, int height);
	int ScreenWidth() const;
	int ScreenHeight() const;
	QSpinBox *screenWidthSpin() const { return width_; }
	QSpinBox *screenHeightSpin() const { return height_; }
	QPushButton *screenWidthReset() const { return width_reset_; }
	QPushButton *screenHeightReset() const { return height_reset_; }
	QCheckBox *softBreakBox() const { return soft_; }
	/// Suble option "Aligning the widest image to the screen automatically" (default on).
	void SetFitWidest(bool on);
	bool FitWidest() const;
	QCheckBox *fitWidestBox() const { return fit_; }
	/// Aegisub option "Video/Slider/Show Keyframes" (was: keyframes in the video slider; default on).
	void SetShowPagesInSlider(bool on);
	bool ShowPagesInSlider() const;
	QCheckBox *showPagesBox() const { return slider_pages_; }
	/// Aegisub option "Tool/Visual/Autohide" (default off).
	void SetVisualToolsAutohide(bool on);
	bool VisualToolsAutohide() const;
	QCheckBox *autohideBox() const { return autohide_; }
	/// Aegisub option "Path/Screenshot": where Save PNG snapshot writes. "?pages" is the folder of the page
	/// image (Aegisub's "?video"), "?script" the folder of the project, "." the current folder.
	void SetScreenshotPath(QString const &path);
	QString ScreenshotPath() const;
	QComboBox *screenshotBox() const { return screenshot_; }
	/// Aegisub option "Subtitle/Grid/Hide Overrides Char": what Simplify Tags puts in place of a tag block.
	void SetHideChar(QString const &symbol);
	QString HideChar() const;
	QLineEdit *hideCharEdit() const { return hide_char_; }
	/// Seconds between the automatic copies; 0 turns them off (Aegisub's "App/Auto/Save" together with
	/// "App/Auto/Save Every Seconds", which the Backup page shows as an Enable box and an interval).
	void SetAutosaveSeconds(int seconds);
	int AutosaveSeconds() const;
	QSpinBox *autosaveBox() const { return autosave_; }
	QCheckBox *autosaveEnableBox() const { return autosave_enable_; }
	/// Aegisub option "Path/Auto/Save" (default "?user/autosave", the folder Aegisub's manual names and
	/// its own dialog shows; ?state is the same folder here); path tokens are allowed.
	void SetAutosavePath(QString const &path);
	QString AutosavePath() const;
	QLineEdit *autosavePathEdit() const { return autosave_path_; }
	QPushButton *autosavePathBrowse() const { return autosave_browse_; }
	/// Aegisub option "App/Auto/Save on Every Change" (default off).
	void SetAutosaveEveryChange(bool on);
	bool AutosaveEveryChange() const;
	QCheckBox *autosaveEveryChangeBox() const { return autosave_change_; }
	/// Aegisub option "App/Auto/Backup" (default on): a copy of the project as it was, made when it opens.
	void SetBackupOnOpen(bool on);
	bool BackupOnOpen() const;
	QCheckBox *backupEnableBox() const { return backup_enable_; }
	/// Aegisub option "Path/Auto/Backup" (default "?user/autoback").
	void SetBackupPath(QString const &path);
	QString BackupPath() const;
	QLineEdit *backupPathEdit() const { return backup_path_; }
	QPushButton *backupPathBrowse() const { return backup_browse_; }
	/// Suble's own: whether the window itself is dark or light (dark by default).
	void SetThemeMode(theme::Mode mode);
	theme::Mode ThemeMode() const;
	QComboBox *themeBox() const { return theme_; }
	/// The colour theme the Colors page shows ("Factory" is Aegisub's own set).
	QString ColourTheme() const;
	void SetColourTheme(QString const &theme);
	QComboBox *colourThemeBox() const { return colour_theme_; }
	QPushButton *themeCreditButton() const { return theme_credit_; }
	/// Where the colour themes come from (themes/README.md credits it too).
	static constexpr const char *kThemesUrl = "https://github.com/sgt0/aegisub-themes";
	/// The colours of the Colors page, by Aegisub's names ("Subtitle/Syntax/Tags" and the like).
	void SetColour(QString const &name, QColor const &colour);
	QColor Colour(QString const &name) const;
	QStringList ColourNames() const;
	QPushButton *colourButton(QString const &name) const { return colour_buttons_.value(name); }
	/// Aegisub option "Subtitle/Grid/Highlight Subtitles in Frame" (default on); here it is the page
	/// on the screen rather than the frame of a video.
	void SetHighlightCurrentPage(bool on);
	bool HighlightCurrentPage() const;
	QCheckBox *highlightPageBox() const { return highlight_page_; }
	/// Aegisub option "App/Call Tips" (default off, as in Aegisub).
	void SetCallTips(bool on);
	bool CallTips() const;
	QCheckBox *callTipsBox() const { return calltips_; }
	/// Aegisub option "Subtitle/Highlight/Syntax" (default on).
	void SetSyntaxHighlighting(bool on);
	bool SyntaxHighlighting() const;
	QCheckBox *syntaxBox() const { return syntax_; }
	/// Aegisub option "Subtitle/Grid/Focus Allow" (default on).
	void SetFocusGridOnClick(bool on);
	bool FocusGridOnClick() const;
	QCheckBox *focusGridBox() const { return grid_focus_; }
	/// Aegisub option "Tool/Translation Assistant/Skip Whitespace" (default on).
	void SetSkipWhitespace(bool on);
	bool SkipWhitespace() const;
	QCheckBox *skipWhitespaceBox() const { return skip_whitespace_; }
	/// Aegisub's OptionFont for "Subtitle/Edit Box/" and "Subtitle/Grid/".
	void SetEditBoxFont(QFont const &font);
	QFont EditBoxFont() const;
	QLineEdit *editFontEdit() const { return edit_font_; }
	void SetGridFont(QFont const &font);
	QFont GridFont() const;
	QLineEdit *gridFontEdit() const { return grid_font_; }
	/// Aegisub option "Path/Dictionary" (default "?user/dictionaries"): where downloaded dictionaries
	/// and the person's own word list go. Aegisub shows it on the Interface page.
	void SetDictionaryPath(QString const &path);
	QString DictionaryPath() const;
	QLineEdit *dictionaryPathEdit() const { return dictionary_path_; }
	QPushButton *dictionaryPathBrowse() const { return dictionary_browse_; }
	/// Aegisub option "App/Show Toolbar" (default on).
	void SetShowToolbar(bool on);
	bool ShowToolbar() const;
	void SetToolbarIconSize(int size);
	int ToolbarIconSize() const;
	void SetEditBarIconSize(int size);
	int EditBarIconSize() const;
	QCheckBox *showToolbarBox() const { return toolbar_show_; }
	/// Aegisub option "App/Auto/Load Linked Files": 0 never, 1 always, 2 ask. For Suble these are the
	/// linked page images of a project; the default is Always, because the pages are the content.
	void SetLoadLinkedFiles(int mode);
	int LoadLinkedFiles() const;
	QComboBox *loadLinkedBox() const { return load_linked_; }
	/// Aegisub option "Limits/Undo Levels" (2..10000, default 50).
	void SetUndoLevels(int levels);
	int UndoLevels() const;
	QSpinBox *undoLevelsSpin() const { return undo_levels_; }
	/// Aegisub option "Colour/Visual Tools/Shaded Area Alpha" (0..1 by 0.1, default 0.5).
	void SetShadedAreaAlpha(double alpha);
	double ShadedAreaAlpha() const;
	QDoubleSpinBox *shadedAlphaSpin() const { return shaded_alpha_; }
	/// Suble's own: the font size Fit text will not go under (requirements section 10).
	void SetFitMinSize(int size);
	int FitMinSize() const;
	QSpinBox *fitMinSizeSpin() const { return fit_min_size_; }
	/// Aegisub option "Limits/MRU" (0..16, default 16): how many files the Recent menus hold.
	void SetMruFiles(int count);
	int MruFiles() const;
	QSpinBox *mruFilesSpin() const { return mru_files_; }
	int ScrollStep() const;
	QSpinBox *scrollSpin() const { return scroll_; }

	static constexpr int kDefaultScrollStep = 240;
	static constexpr int kDefaultZoomIndex = 3;
	static constexpr int kDefaultScreenWidth = 960;    // Aegisub: 1920x1080 video at 50%
	static constexpr int kDefaultScreenHeight = 540;
	// defaults: plain wheel scrolls the pages, Shift scrolls them sideways (both Suble), Ctrl zooms (as in Aegisub)
	static constexpr int kDefaultWheel[3] = {7, 2, 8};
	// Aegisub's defaults from default_config.json
	static constexpr bool kDefaultShowPagesInSlider = true;    // Video/Slider/Show Keyframes
	static constexpr bool kDefaultVisualToolsAutohide = false; // Tool/Visual/Autohide
	static constexpr const char *kDefaultScreenshotPath = "?pages";   // Aegisub: ?video
	static constexpr const char *kDefaultDictionaryPath = "?user/dictionaries";   // Path/Dictionary
	static constexpr bool kDefaultCallTips = false;            // App/Call Tips, off as in Aegisub
	static constexpr bool kDefaultSyntaxHighlighting = true;   // Subtitle/Highlight/Syntax
	static constexpr bool kDefaultFocusGridOnClick = true;     // Subtitle/Grid/Focus Allow
	static constexpr bool kDefaultSkipWhitespace = true;       // Tool/Translation Assistant/Skip Whitespace
	static constexpr bool kDefaultShowToolbar = true;          // App/Show Toolbar
	static constexpr int kDefaultLoadLinked = 1;               // App/Auto/Load Linked Files; Aegisub asks (2)
	static constexpr int kDefaultToolbarIconSize = 16;         // App/Toolbar Icon Size
	static constexpr int kDefaultEditBarIconSize = 16;         // app/edit_bar_icon_size, Suble's own
	static constexpr int kDefaultUndoLevels = 50;              // Limits/Undo Levels
	static constexpr int kDefaultMruFiles = 16;                // Limits/MRU
	static constexpr int kDefaultFitMinSize = 8;               // Suble's own: Fit text's smallest size
	static constexpr bool kDefaultAutosaveOn = true;           // App/Auto/Save
	static constexpr int kDefaultAutosaveSeconds = 60;         // App/Auto/Save Every Seconds
	static constexpr const char *kDefaultAutosavePath = "?user/autosave";    // Path/Auto/Save
	static constexpr bool kDefaultAutosaveEveryChange = false; // App/Auto/Save on Every Change
	static constexpr bool kDefaultBackupOn = true;             // App/Auto/Backup
	static constexpr const char *kDefaultBackupPath = "?user/autoback";      // Path/Auto/Backup

private:
	QWidget *BuildGeneralPage();
	QWidget *BuildScreenPage(int scroll_step);
	QWidget *BuildInterfacePage(bool soft_line_break);
	QWidget *BuildColoursPage();
	QWidget *BuildBackupPage();
	void PickColour(QString const &name);
	void ShowTheme();   ///< put the chosen theme's colours on the swatches
	void BrowseInto(QLineEdit *edit);
	void ChooseFont(QLineEdit *edit);
	static void ShowFont(QLineEdit *edit, QFont const &font);
	static QFont FontOf(QLineEdit const *edit);

	QSpinBox *scroll_ = nullptr;
	QLineEdit *hide_char_ = nullptr;
	QSpinBox *autosave_ = nullptr;
	QCheckBox *soft_ = nullptr;
	QCheckBox *fit_ = nullptr;
	QComboBox *zoom_ = nullptr;
	QComboBox *wheel_[3] = {nullptr, nullptr, nullptr};
	QSpinBox *width_ = nullptr;
	QSpinBox *height_ = nullptr;
	QPushButton *width_reset_ = nullptr;
	QPushButton *height_reset_ = nullptr;
	QCheckBox *slider_pages_ = nullptr;
	QCheckBox *autohide_ = nullptr;
	QComboBox *screenshot_ = nullptr;
	QString screenshot_custom_;        ///< a screenshot folder set by hand, kept while the drop-down is untouched
	bool screenshot_touched_ = false;
	QCheckBox *autosave_enable_ = nullptr;
	QLineEdit *autosave_path_ = nullptr;
	QPushButton *autosave_browse_ = nullptr;
	QCheckBox *autosave_change_ = nullptr;
	QCheckBox *backup_enable_ = nullptr;
	QLineEdit *backup_path_ = nullptr;
	QPushButton *backup_browse_ = nullptr;
	QComboBox *theme_ = nullptr;
	QComboBox *colour_theme_ = nullptr;
	QPushButton *theme_credit_ = nullptr;
	QWidget *colours_page_ = nullptr;   ///< the tallest page, which decides how big the window opens
	QHash<QString, QPushButton *> colour_buttons_;
	QHash<QString, QColor> colour_values_;
	QCheckBox *highlight_page_ = nullptr;
	QCheckBox *calltips_ = nullptr;
	QCheckBox *syntax_ = nullptr;
	QCheckBox *grid_focus_ = nullptr;
	QCheckBox *skip_whitespace_ = nullptr;
	QLineEdit *edit_font_ = nullptr;
	QPushButton *edit_font_choose_ = nullptr;
	QLineEdit *grid_font_ = nullptr;
	QPushButton *grid_font_choose_ = nullptr;
	QLineEdit *dictionary_path_ = nullptr;
	QPushButton *dictionary_browse_ = nullptr;
	QCheckBox *toolbar_show_ = nullptr;
	QComboBox *load_linked_ = nullptr;
	QSpinBox *toolbar_icon_size_ = nullptr;
	QSpinBox *edit_bar_icon_size_ = nullptr;
	QSpinBox *undo_levels_ = nullptr;
	QSpinBox *fit_min_size_ = nullptr;
	QDoubleSpinBox *shaded_alpha_ = nullptr;
	QSpinBox *mru_files_ = nullptr;
};

}
