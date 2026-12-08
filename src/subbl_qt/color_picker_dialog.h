// Select Color (Aegisub dialog_colorpicker.cpp): colour spectrum, RGB/HSL/HSV inputs, recent colours and a
// screenshot picker. Modeless: the colour is reported live through on_change, like Aegisub's callback.
#pragma once
#include <QDialog>
#include <QImage>
#include <QPoint>
#include <QWidget>
#include <functional>
#include <vector>

#include <libaegisub/color.h>

class QComboBox;
class QLineEdit;
class QPushButton;
class QSpinBox;

namespace subbl_qt {

/// The 2D spectrum or a 1D slider (Aegisub ColorPickerSpectrum).
class SpectrumControl : public QWidget {
public:
	enum class Direction { HorzVert, Vert };
	SpectrumControl(Direction direction, QSize size, QWidget *parent = nullptr);
	int X() const { return x_; }
	int Y() const { return y_; }
	void SetXY(int x, int y);
	void SetBackground(QImage const& image);
	std::function<void()> on_change;

protected:
	void paintEvent(QPaintEvent *) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;

private:
	void Drag(QPoint pos);
	Direction direction_;
	QImage image_;
	int x_ = -1, y_ = -1;
};

/// A grid of colour cells in the look of QColorDialog's "Basic colors" (used for Basic, Custom and Recent).
class SwatchGrid : public QWidget {
public:
	SwatchGrid(int cols, int rows, int cell, QWidget *parent = nullptr);
	void SetColors(std::vector<agi::Color> const& colors);
	std::vector<agi::Color> const& Colors() const { return colors_; }
	/// Move to the front (or insert there), dropping the last.
	void AddFirst(agi::Color color);
	/// Number of filled cells; the others are drawn empty and cannot be picked.
	int Used() const { return used_; }
	/// The one selected cell (the last picked here), -1 for none.
	int Selected() const { return selected_; }
	void SetSelected(int index);
	/// Set one cell.
	void SetCell(int index, agi::Color color);
	std::function<void(agi::Color, int index)> on_pick;
	QRect CellRect(int index) const;

protected:
	void paintEvent(QPaintEvent *) override;
	void mousePressEvent(QMouseEvent *e) override;

private:
	int cols_, rows_, cell_;
	std::vector<agi::Color> colors_;
	int used_ = 0;
	int selected_ = -1;
};

/// The magnified mini screenshot (Aegisub ColorPickerScreenDropper): click a pixel to pick it.
class ScreenDropper : public QWidget {
public:
	ScreenDropper(int resolution, int magnification, QWidget *parent = nullptr);
	/// Take the screenshot of the area around this global position.
	void DropFromScreenXY(QPoint global);
	/// Test hook: show this picture instead of a screenshot.
	void SetCapture(QImage const& image);
	QImage const& Capture() const { return capture_; }
	std::function<void(agi::Color)> on_pick;

protected:
	void paintEvent(QPaintEvent *) override;
	void mousePressEvent(QMouseEvent *e) override;

private:
	int res_, mag_;
	QImage capture_;
};

/// The pipette: press and drag (or click, move and click) over the screen to fill the ScreenDropper.
class EyedropperIcon : public QWidget {
public:
	explicit EyedropperIcon(ScreenDropper *target, QWidget *parent = nullptr);
	bool Grabbed() const { return grabbing_; }

protected:
	void keyPressEvent(QKeyEvent *e) override;
	void paintEvent(QPaintEvent *) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;

private:
	void Release();
	ScreenDropper *target_;
	QPoint grab_point_;
	bool grabbing_ = false;   ///< the mouse is captured
	bool is_grabbed_ = false; ///< Aegisub's eyedropper_is_grabbed: the first click already ended
};

class ColorPickerDialog : public QDialog {
public:
	ColorPickerDialog(agi::Color initial, bool alpha, QWidget *parent = nullptr);

	agi::Color color() const { return cur_; }
	void SetColor(agi::Color color);

	/// Called whenever the colour changes (also with the original colour on Cancel).
	std::function<void(agi::Color)> on_change;
	/// Called once when the dialog ends; ok = OK pressed.
	std::function<void(bool ok, agi::Color)> on_finished;

	QComboBox *modeBox() const { return mode_; }
	QSpinBox *rgb(int i) const { return rgb_[i]; }
	QSpinBox *hsl(int i) const { return hsl_[i]; }
	QSpinBox *hsv(int i) const { return hsv_[i]; }
	QSpinBox *alphaBox() const { return alpha_in_; }
	QLineEdit *assEdit() const { return ass_; }
	QLineEdit *htmlEdit() const { return html_; }
	SpectrumControl *spectrum() const { return spectrum_; }
	SpectrumControl *slider() const { return slider_; }
	SpectrumControl *alphaSlider() const { return alpha_slider_; }
	SwatchGrid *recent() const { return recent_; }
	SwatchGrid *basic() const { return basic_; }
	SwatchGrid *custom() const { return custom_; }
	ScreenDropper *dropper() const { return dropper_; }
	QPushButton *okButton() const { return ok_; }
	QPushButton *cancelButton() const { return cancel_; }
	QPushButton *addCustomButton() const { return add_custom_; }
	EyedropperIcon *eyedropper() const { return eyedropper_; }

	/// The colours of the Recent list (8x4) as stored.
	static std::vector<agi::Color> RecentColors();

protected:
	void done(int result) override;

private:
	void UpdateFromRGB(bool dirty = true);
	void UpdateFromHSL(bool dirty = true);
	void UpdateFromHSV(bool dirty = true);
	void UpdateFromAss();
	void UpdateFromHtml();
	void UpdateFromAlpha();
	void SetRGB(agi::Color color);
	void SetHSL(unsigned char r, unsigned char g, unsigned char b);
	void SetHSV(unsigned char r, unsigned char g, unsigned char b);
	void UpdateSpectrumDisplay();
	void OnSpectrumChange();
	void OnSliderChange();
	void OnAlphaSliderChange();
	void OnPickColor(agi::Color color);
	void OnChangeMode();
	QImage MakeSpectrum(int mode) const;
	void Report();

	agi::Color cur_, original_;
	bool spectrum_dirty_ = true;
	bool alpha_;
	SpectrumControl *spectrum_, *slider_, *alpha_slider_;
	QComboBox *mode_;
	QSpinBox *rgb_[3], *hsl_[3], *hsv_[3], *alpha_in_;
	QLineEdit *ass_, *html_;
	QWidget *preview_;
	SwatchGrid *recent_, *basic_, *custom_;
	ScreenDropper *dropper_;
	EyedropperIcon *eyedropper_;
	QPushButton *ok_, *cancel_, *add_custom_;
	QImage rgb_slider_[3], hsl_slider_, hsv_slider_;
	int next_custom_ = 0;
};

}
