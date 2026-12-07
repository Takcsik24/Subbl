// Style Editor (Aegisub dialog_style_editor.cpp): edits one style with a live preview.
#pragma once
#include <QColor>
#include <QDialog>
#include <QPointer>
#include <QPushButton>
#include <QStringList>
#include <functional>

#include "ass_style.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLineEdit;
class QSpinBox;
class QButtonGroup;

namespace subbl_qt {

/// A colour swatch button with an alpha channel (Aegisub ColourButton).
class ColorButton : public QPushButton {
public:
	explicit ColorButton(agi::Color color, QWidget *parent = nullptr);
	agi::Color color() const { return color_; }
	void setColor(agi::Color color);
	/// Called after the user picked a colour.
	std::function<void()> on_changed;
	/// Set by tests to skip the colour dialog.
	std::function<bool(agi::Color &)> pick;
	/// The open (modeless) colour dialog, if any.
	QDialog *picker() const { return picker_.data(); }

private:
	void Pick();
	agi::Color color_;
	QPointer<QDialog> picker_;
};

/// The preview box: the style rendered by libass on a solid background (Aegisub SubtitlesPreview).
class StylePreview : public QWidget {
public:
	explicit StylePreview(QWidget *parent = nullptr);
	void SetStyle(AssStyle const& style);
	void SetText(QString const& text);
	void SetBackground(QColor color);
	/// The rendered picture at the current size.
	QImage Render() const;

protected:
	void paintEvent(QPaintEvent *) override;
	QSize sizeHint() const override { return QSize(100, 60); }

private:
	AssStyle style_;
	QString text_ = "Sample text";
	QColor background_;
};

class StyleEditorDialog : public QDialog {
public:
	StyleEditorDialog(AssStyle const& style, QStringList const& fonts, QWidget *parent = nullptr);

	/// Called by OK and Apply with the edited style. Returning false keeps the dialog open (name conflict).
	std::function<bool(AssStyle const&)> on_apply;

	/// The style as the controls show it now.
	AssStyle Style() const;

	QLineEdit *nameEdit() const { return name_; }
	QComboBox *fontBox() const { return font_; }
	QDoubleSpinBox *fontSize() const { return size_; }
	QCheckBox *bold() const { return bold_; }
	QCheckBox *italic() const { return italic_; }
	QCheckBox *underline() const { return underline_; }
	QCheckBox *strikeout() const { return strikeout_; }
	ColorButton *colorButton(int i) const { return colors_[i]; }
	QSpinBox *margin(int i) const { return margins_[i]; }
	QDoubleSpinBox *outline() const { return outline_; }
	QDoubleSpinBox *shadow() const { return shadow_; }
	QComboBox *borderStyle() const { return border_; }
	QDoubleSpinBox *scaleX() const { return scale_x_; }
	QDoubleSpinBox *scaleY() const { return scale_y_; }
	QDoubleSpinBox *angle() const { return angle_; }
	QDoubleSpinBox *spacing() const { return spacing_; }
	QComboBox *encoding() const { return encoding_; }
	QButtonGroup *alignment() const { return align_; }
	QLineEdit *previewText() const { return preview_text_; }
	StylePreview *preview() const { return preview_; }
	QPushButton *okButton() const { return ok_; }
	QPushButton *applyButton() const { return apply_; }

	static int ControlToAlign(int n);
	static int AlignToControl(int n);
	static int ControlToBorderStyle(int choice);
	static int BorderStyleToControl(int border_style);

private:
	void Apply(bool close);
	void UpdatePreview();

	AssStyle work_;
	QLineEdit *name_ = nullptr, *preview_text_ = nullptr;
	QComboBox *font_ = nullptr, *border_ = nullptr, *encoding_ = nullptr;
	QDoubleSpinBox *size_ = nullptr, *outline_ = nullptr, *shadow_ = nullptr, *scale_x_ = nullptr, *scale_y_ = nullptr,
	               *angle_ = nullptr, *spacing_ = nullptr;
	QCheckBox *bold_ = nullptr, *italic_ = nullptr, *underline_ = nullptr, *strikeout_ = nullptr;
	ColorButton *colors_[4] = {};
	QSpinBox *margins_[3] = {};
	QButtonGroup *align_ = nullptr;
	StylePreview *preview_ = nullptr;
	QPushButton *ok_ = nullptr, *apply_ = nullptr;
};

}
