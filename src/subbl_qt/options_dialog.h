// Options window (Aegisub layout: a list of pages on the left). Pages so far: Interface and Screen
// (Aegisub's Video page, with the audio and script resolution items removed; requirements section 13).
#pragma once
#include <QDialog>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QPushButton;
class QSpinBox;

namespace subbl_qt {

class OptionsDialog : public QDialog {
public:
	explicit OptionsDialog(int scroll_step, bool soft_line_break = false, QWidget *parent = nullptr);
	bool SoftLineBreak() const;
	/// Aegisub option "Video/Default Zoom": index into 12.5%, 25%, ... 300% (Aegisub default 7 = 100%; Subbl uses 3 = 50%).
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
	/// Subbl option "Aligning the widest image to the screen automatically" (default on).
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
	/// Aegisub option "Video/No LayoutRes in Script": 0 never, 1 ask, 2 always set from the pages,
	/// 3 always set from the script resolution (Aegisub default 1).
	void SetMissingLayoutRes(int action);
	int MissingLayoutRes() const;
	QComboBox *missingLayoutResBox() const { return no_layoutres_; }
	/// Aegisub option "Video/LayoutRes Mismatch": 0 never, 1 when the aspect ratio changes, 2 always (default 1).
	void SetLayoutResMismatch(int condition);
	int LayoutResMismatch() const;
	QComboBox *layoutResMismatchBox() const { return layoutres_mismatch_; }
	/// Aegisub options "Video/Untagged Matrix Warning" and "Video/HDR Video Warning" (both default on).
	void SetUntaggedMatrixWarning(bool on);
	bool UntaggedMatrixWarning() const;
	QCheckBox *untaggedMatrixBox() const { return untagged_matrix_; }
	void SetHdrWarning(bool on);
	bool HdrWarning() const;
	QCheckBox *hdrWarningBox() const { return hdr_warning_; }
	/// Aegisub options "Video/No YCbCr Matrix in Script" and "Video/YCbCr Matrix Mismatch":
	/// 0 never, 1 ask, 2 always set (both default 1).
	void SetMissingYCbCr(int action);
	int MissingYCbCr() const;
	QComboBox *missingYCbCrBox() const { return no_ycbcr_; }
	void SetYCbCrMismatch(int action);
	int YCbCrMismatch() const;
	QComboBox *ycbcrMismatchBox() const { return ycbcr_mismatch_; }
	/// Aegisub option "Subtitle/Grid/Hide Overrides Char": what Simplify Tags puts in place of a tag block.
	void SetHideChar(QString const &symbol);
	QString HideChar() const;
	QLineEdit *hideCharEdit() const { return hide_char_; }
	/// Seconds between the automatic copies; 0 turns them off (Aegisub's App/Auto/Save).
	void SetAutosaveSeconds(int seconds);
	int AutosaveSeconds() const;
	QSpinBox *autosaveBox() const { return autosave_; }
	int ScrollStep() const;
	QSpinBox *scrollSpin() const { return scroll_; }

	static constexpr int kDefaultScrollStep = 240;
	static constexpr int kDefaultZoomIndex = 3;
	static constexpr int kDefaultScreenWidth = 960;    // Aegisub: 1920x1080 video at 50%
	static constexpr int kDefaultScreenHeight = 540;
	// defaults: plain wheel scrolls the pages, Shift scrolls them sideways (both Subbl), Ctrl zooms (as in Aegisub)
	static constexpr int kDefaultWheel[3] = {7, 2, 8};
	// Aegisub's defaults from default_config.json
	static constexpr bool kDefaultShowPagesInSlider = true;    // Video/Slider/Show Keyframes
	static constexpr bool kDefaultVisualToolsAutohide = false; // Tool/Visual/Autohide
	static constexpr const char *kDefaultScreenshotPath = "?pages";   // Aegisub: ?video
	static constexpr int kDefaultMissingLayoutRes = 1;         // ask
	static constexpr int kDefaultLayoutResMismatch = 1;        // when the aspect ratio changes
	static constexpr bool kDefaultUntaggedMatrixWarning = true;
	static constexpr bool kDefaultHdrWarning = true;
	static constexpr int kDefaultMissingYCbCr = 1;             // ask
	static constexpr int kDefaultYCbCrMismatch = 1;            // ask

private:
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
	QComboBox *no_layoutres_ = nullptr;
	QComboBox *layoutres_mismatch_ = nullptr;
	QCheckBox *untagged_matrix_ = nullptr;
	QCheckBox *hdr_warning_ = nullptr;
	QComboBox *no_ycbcr_ = nullptr;
	QComboBox *ycbcr_mismatch_ = nullptr;
	QString screenshot_custom_;        ///< a screenshot folder set by hand, kept while the drop-down is untouched
	bool screenshot_touched_ = false;
};

}
