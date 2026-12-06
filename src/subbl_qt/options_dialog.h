// Options window (Aegisub layout: a list of pages on the left). One page so far: Interface.
#pragma once
#include <QDialog>

class QCheckBox;
class QComboBox;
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
	/// Height of the screen pane in pixels: used when images are opened and by Reset Screen Pan.
	void SetScreenHeight(int pixels);
	int ScreenHeight() const;
	QSpinBox *screenHeightSpin() const { return height_; }
	QCheckBox *softBreakBox() const { return soft_; }
	int ScrollStep() const;
	QSpinBox *scrollSpin() const { return scroll_; }

	static constexpr int kDefaultScrollStep = 240;
	static constexpr int kDefaultZoomIndex = 3;
	static constexpr int kDefaultScreenHeight = 500;
	// defaults: plain wheel scrolls the pages (Subbl), Ctrl zooms, Shift pans (as in Aegisub)
	static constexpr int kDefaultWheel[3] = {7, 2, 4};

private:
	QSpinBox *scroll_ = nullptr;
	QCheckBox *soft_ = nullptr;
	QComboBox *zoom_ = nullptr;
	QComboBox *wheel_[3] = {nullptr, nullptr, nullptr};
	QSpinBox *height_ = nullptr;
};

}
