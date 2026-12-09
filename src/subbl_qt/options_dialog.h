// Options window (Aegisub layout: a list of pages on the left). One page so far: Interface.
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
};

}
