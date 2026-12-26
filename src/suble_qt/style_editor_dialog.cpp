#include "style_editor_dialog.h"

#include "icons.h"

#include "color_picker_dialog.h"
#include <algorithm>
#include <cmath>
#include "i18n.h"

#include "suble/page_layout.h"
#include "suble/page_renderer.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

namespace suble_qt {

namespace {
QColor ToQColor(agi::Color c) { return QColor(c.r, c.g, c.b, 255 - c.a); }   // ASS alpha 0 = opaque

QString FormatTime(int ms) {
	const int cs = ms / 10;
	return QString("%1:%2:%3.%4").arg(cs / 360000).arg(cs / 6000 % 60, 2, 10, QChar('0'))
		.arg(cs / 100 % 60, 2, 10, QChar('0')).arg(cs % 100, 2, 10, QChar('0'));
}

constexpr const char *kDefaultPreviewText = "Suble\\N0123 \xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E";
}

// ---- ColorButton ----

ColorButton::ColorButton(agi::Color color, QWidget *parent) : QPushButton(parent), color_(color) {
	setFixedSize(55, 24);
	connect(this, &QPushButton::clicked, this, [this] { Pick(); });
	setColor(color);
}

void ColorButton::setColor(agi::Color color) {
	color_ = color;
	const QColor c = ToQColor(color);
	setStyleSheet(QString("QPushButton { background-color: rgb(%1,%2,%3); border: 1px solid #666; }")
	              .arg(c.red()).arg(c.green()).arg(c.blue()));
}

void ColorButton::Pick() {
	if (pick) {
		agi::Color picked = color_;
		if (!pick(picked)) return;
		setColor(picked);
		if (on_changed) on_changed();
		return;
	}
	if (picker_ && picker_->isVisible()) {
		picker_->raise();
		picker_->activateWindow();
		return;
	}
	// Aegisub's GetColorFromUser: the colour follows the dialog live; Cancel gives the original back.
	// The dialog is modeless and belongs to the window of this button.
	auto *dialog = new ColorPickerDialog(color_, true, window());
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	dialog->on_change = [this](agi::Color c) {
		setColor(c);
		if (on_changed) on_changed();
	};
	picker_ = dialog;
	dialog->show();
}

// ---- StylePreview ----

StylePreview::StylePreview(QWidget *parent) : QWidget(parent), background_(125, 153, 176) {
	setMinimumSize(100, 60);
	setObjectName("stylePreview");
}

void StylePreview::SetStyle(AssStyle const& style) { style_ = style; update(); }
void StylePreview::SetText(QString const& text) { text_ = text; update(); }
void StylePreview::SetBackground(QColor color) { background_ = color; update(); }

QImage StylePreview::Render() const {
	// Drawn in device pixels so it is sharp on scaled (high DPI) screens; the sizes are scaled to keep the
	// text as large, relative to the box, as at 100%.
	const double dpr = devicePixelRatioF();
	const int w = std::max(1, int(std::lround(width() * dpr))), h = std::max(1, int(std::lround(height() * dpr)));
	QImage image(w, h, QImage::Format_ARGB32_Premultiplied);
	image.setDevicePixelRatio(dpr);
	image.fill(background_);

	// Like Aegisub's SubtitlesPreview: the style is "Default", centred, without margins, one line "{\q2}text",
	// script resolution = size of the box.
	AssStyle style = style_;
	style.name = "Default";
	style.alignment = 5;
	style.Margin = {0, 0, 0};
	style.fontsize *= dpr;
	style.outline_w *= dpr;
	style.shadow_w *= dpr;
	style.spacing *= dpr;
	style.UpdateData();
	const auto slot = suble::PageLayout::SlotOf(0);
	QString script = QString(
		"[Script Info]\nScriptType: v4.00+\nPlayResX: %1\nPlayResY: %2\nWrapStyle: 0\n\n"
		"[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, "
		"Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, "
		"MarginL, MarginR, MarginV, Encoding\n%3\n\n"
		"[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
		"Dialogue: 0,%4,%5,Default,,0,0,0,,{\\q2}%6\n")
		.arg(w).arg(h).arg(QString::fromStdString(style.GetEntryData()))
		.arg(FormatTime(slot.start_ms)).arg(FormatTime(slot.end_ms)).arg(text_);
	try {
		suble::PageRenderer renderer;
		renderer.SetScript(script.toStdString());
		auto overlay = renderer.Render(suble::Page{w, h}, 0);
		auto bgra = suble::PageRenderer::Composite(overlay);
		if (bgra.size() == size_t(w) * size_t(h) * 4) {
			QImage layer(bgra.data(), w, h, w * 4, QImage::Format_ARGB32_Premultiplied);
			QPainter p(&image);
			p.drawImage(QRectF(0, 0, w / dpr, h / dpr), layer);
		}
	}
	catch (...) {
	}
	return image;
}

void StylePreview::paintEvent(QPaintEvent *) {
	QPainter p(this);
	p.drawImage(0, 0, Render());   // device pixel ratio set: drawn 1:1 on the screen
}

// ---- StyleEditorDialog ----

namespace {
const char *const kEncodings[] = {
	"-1 - Auto-detect base direction (libass only)", "0 - ANSI", "1 - Default", "2 - Symbol", "77 - Mac",
	"128 - Shift_JIS", "129 - Hangeul", "130 - Johab", "134 - GB2312", "136 - Chinese BIG5", "161 - Greek",
	"162 - Turkish", "163 - Vietnamese", "177 - Hebrew", "178 - Arabic", "186 - Baltic", "204 - Russian",
	"222 - Thai", "238 - East European", "255 - OEM",
};

QDoubleSpinBox *Spin(double min, double max, double step, int digits, double value) {
	auto *s = new QDoubleSpinBox;
	s->setRange(min, max);
	s->setSingleStep(step);
	s->setDecimals(digits);
	s->setValue(value);
	return s;
}
}

StyleEditorDialog::StyleEditorDialog(AssStyle const& style, QStringList const& fonts, QWidget *parent)
: QDialog(parent), work_(style) {
	setWindowTitle(T("Style Editor"));
	setWindowIcon(Icon("style_toolbutton"));   // as Aegisub's dialog_style_editor.cpp: SetIcons(GETICONS(style_toolbutton))
	setObjectName("styleEditor");
	auto qs = [](std::string const& s) { return QString::fromStdString(s); };

	// Style name
	auto *name_box = new QGroupBox(T("Style Name"));
	auto *name_row = new QHBoxLayout(name_box);
	name_ = new QLineEdit(qs(style.name));
	name_->setToolTip(T("Style name"));
	name_row->addWidget(name_);

	// Font
	auto *font_box = new QGroupBox(T("Font"));
	auto *font_col = new QVBoxLayout(font_box);
	font_ = new QComboBox;
	font_->setEditable(true);
	font_->addItems(fonts);
	font_->setEditText(qs(style.font));
	font_->setToolTip(T("Font face"));
	size_ = Spin(0, 10000, 1, 0, style.fontsize);
	size_->setToolTip(T("Font size"));
	auto *font_top = new QHBoxLayout;
	font_top->addWidget(font_, 1);
	font_top->addWidget(size_);
	font_col->addLayout(font_top);
	bold_ = new QCheckBox(T("&Bold"));
	italic_ = new QCheckBox(T("&Italic"));
	underline_ = new QCheckBox(T("&Underline"));
	strikeout_ = new QCheckBox(T("&Strikeout"));
	bold_->setChecked(style.bold);
	italic_->setChecked(style.italic);
	underline_->setChecked(style.underline);
	strikeout_->setChecked(style.strikeout);
	auto *font_bottom = new QHBoxLayout;
	font_bottom->addStretch(1);
	for (auto *c : {bold_, italic_, underline_, strikeout_}) font_bottom->addWidget(c);
	font_bottom->addStretch(1);
	font_col->addLayout(font_bottom);

	// Colors
	auto *color_box = new QGroupBox(T("Colors"));
	auto *color_row = new QHBoxLayout(color_box);
	const agi::Color initial[4] = {style.primary, style.secondary, style.outline, style.shadow};
	const char *labels[4] = {"Primary", "Secondary", "Outline", "Shadow"};
	const char *tips[4] = {"Choose primary color", "Choose secondary color", "Choose outline color", "Choose shadow color"};
	color_row->addStretch(1);
	for (int i = 0; i < 4; ++i) {
		auto *col = new QVBoxLayout;
		auto *label = new QLabel(T(labels[i]));
		label->setAlignment(Qt::AlignCenter);
		colors_[i] = new ColorButton(initial[i]);
		colors_[i]->setToolTip(T(tips[i]));
		colors_[i]->setObjectName(QString("color%1").arg(i));
		colors_[i]->on_changed = [this] { UpdatePreview(); };
		col->addWidget(label);
		col->addWidget(colors_[i], 0, Qt::AlignCenter);
		color_row->addLayout(col);
	}
	color_row->addStretch(1);

	// Margins and alignment
	auto *margin_box = new QGroupBox(T("Margins"));
	auto *margin_row = new QHBoxLayout(margin_box);
	const char *margin_labels[3] = {"Left", "Right", "Vert"};
	const char *margin_tips[3] = {"Distance from left edge, in pixels", "Distance from right edge, in pixels",
	                              "Distance from top/bottom edge, in pixels"};
	margin_row->addStretch(1);
	for (int i = 0; i < 3; ++i) {
		auto *col = new QVBoxLayout;
		auto *label = new QLabel(T(margin_labels[i]));
		label->setAlignment(Qt::AlignCenter);
		margins_[i] = new QSpinBox;
		margins_[i]->setRange(-9999, 99999);
		margins_[i]->setValue(style.Margin[i]);
		margins_[i]->setToolTip(T(margin_tips[i]));
		col->addWidget(label);
		col->addWidget(margins_[i]);
		margin_row->addLayout(col);
	}
	margin_row->addStretch(1);

	auto *align_box = new QGroupBox(T("Alignment"));
	align_box->setToolTip(T("Alignment in screen, in numpad style"));
	auto *align_grid = new QGridLayout(align_box);
	align_ = new QButtonGroup(this);
	const char *numpad[9] = {"7", "8", "9", "4", "5", "6", "1", "2", "3"};
	for (int i = 0; i < 9; ++i) {
		auto *radio = new QRadioButton(numpad[i]);
		align_->addButton(radio, i);
		align_grid->addWidget(radio, i / 3, i % 3);
	}
	align_->button(AlignToControl(style.alignment))->setChecked(true);

	// Outline
	auto *outline_box = new QGroupBox(T("Outline"));
	auto *outline_row = new QHBoxLayout(outline_box);
	outline_ = Spin(0, 1000, 0.1, 2, style.outline_w);
	shadow_ = Spin(0, 1000, 0.1, 2, style.shadow_w);
	border_ = new QComboBox;
	border_->addItem(T("Outline"));
	border_->addItem(T("Border boxes"));
	border_->addItem(T("Shadow box (libass only)"));
	border_->setCurrentIndex(BorderStyleToControl(style.borderstyle));
	outline_->setToolTip(T("Outline width, in pixels"));
	shadow_->setToolTip(T("Shadow distance, in pixels"));
	border_->setToolTip(T("Whether to draw a normal outline or opaque boxes around the text"));
	outline_row->addWidget(new QLabel(T("Outline:")));
	outline_row->addWidget(outline_);
	outline_row->addWidget(new QLabel(T("Shadow:")));
	outline_row->addWidget(shadow_);
	outline_row->addWidget(new QLabel(T("Border style:")));
	outline_row->addWidget(border_);

	// Miscellaneous
	auto *misc_box = new QGroupBox(T("Miscellaneous"));
	auto *misc = new QGridLayout(misc_box);
	scale_x_ = Spin(0, 10000, 1, 2, style.scalex);
	scale_y_ = Spin(0, 10000, 1, 2, style.scaley);
	angle_ = Spin(-360, 360, 1, 2, style.angle);
	spacing_ = Spin(0, 1000, 0.1, 3, style.spacing);
	scale_x_->setToolTip(T("Scale X, in percentage"));
	scale_y_->setToolTip(T("Scale Y, in percentage"));
	angle_->setToolTip(T("Angle to rotate in Z axis, in degrees"));
	spacing_->setToolTip(T("Character spacing, in pixels"));
	misc->addWidget(new QLabel(T("Scale X%:")), 0, 0);
	misc->addWidget(scale_x_, 0, 1);
	misc->addWidget(new QLabel(T("Scale Y%:")), 0, 2);
	misc->addWidget(scale_y_, 0, 3);
	misc->addWidget(new QLabel(T("Rotation:")), 1, 0);
	misc->addWidget(angle_, 1, 1);
	misc->addWidget(new QLabel(T("Spacing:")), 1, 2);
	misc->addWidget(spacing_, 1, 3);
	encoding_ = new QComboBox;
	encoding_->setToolTip(T("Encoding, only useful in unicode if the font doesn't have the proper unicode mapping"));
	int selected = -1, default_index = -1;
	for (int i = 0; i < int(std::size(kEncodings)); ++i) {
		QString e = QString::fromUtf8(kEncodings[i]);
		encoding_->addItem(e);
		if (e.section(" - ", 0, 0).toInt() == style.encoding) selected = i;
		if (e.startsWith("1 ")) default_index = i;
	}
	encoding_->setCurrentIndex(selected >= 0 ? selected : default_index);
	misc->addWidget(new QLabel(T("Encoding:")), 2, 0);
	misc->addWidget(encoding_, 2, 1, 1, 3);

	// Preview
	auto *preview_box = new QGroupBox(T("Preview"));
	auto *preview_col = new QVBoxLayout(preview_box);
	preview_ = new StylePreview;
	preview_->setToolTip(T("Preview of current style"));
	QSettings settings;
	preview_text_ = new QLineEdit(settings.value("style_editor/preview_text", QString::fromUtf8(kDefaultPreviewText)).toString());
	preview_text_->setToolTip(T("Text to be used for the preview"));
	QColor back = settings.value("style_editor/preview_color", QColor(125, 153, 176)).value<QColor>();
	auto *back_button = new ColorButton(agi::Color(back.red(), back.green(), back.blue()));
	back_button->setToolTip(T("Color of preview background"));
	back_button->setObjectName("previewColor");
	back_button->on_changed = [this, back_button] {
		QColor c = ToQColor(back_button->color());
		c.setAlpha(255);
		preview_->SetBackground(c);
		QSettings().setValue("style_editor/preview_color", c);
	};
	preview_->SetBackground(back);
	auto *preview_row = new QHBoxLayout;
	preview_row->addWidget(preview_text_, 1);
	preview_row->addWidget(back_button);
	preview_col->addWidget(preview_, 1);
	preview_col->addLayout(preview_row);

	// Buttons
	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply);
	ok_ = buttons->button(QDialogButtonBox::Ok);
	apply_ = buttons->button(QDialogButtonBox::Apply);
	connect(ok_, &QPushButton::clicked, this, [this] { Apply(true); });
	connect(apply_, &QPushButton::clicked, this, [this] { Apply(false); });
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *left = new QVBoxLayout;
	left->addWidget(name_box);
	left->addWidget(font_box);
	left->addWidget(color_box);
	auto *margin_align = new QHBoxLayout;
	margin_align->addWidget(margin_box, 1);
	margin_align->addWidget(align_box);
	left->addLayout(margin_align);
	auto *right = new QVBoxLayout;
	right->addWidget(outline_box);
	right->addWidget(misc_box);
	right->addWidget(preview_box, 1);
	auto *columns = new QHBoxLayout;
	columns->addLayout(left);
	columns->addLayout(right, 1);
	auto *main = new QVBoxLayout(this);
	main->addLayout(columns, 1);
	main->addWidget(buttons);

	// the preview follows every control
	for (auto *s : {size_, outline_, shadow_, scale_x_, scale_y_, angle_, spacing_})
		connect(s, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) { UpdatePreview(); });
	for (auto *s : margins_) connect(s, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { UpdatePreview(); });
	for (auto *c : {bold_, italic_, underline_, strikeout_}) connect(c, &QCheckBox::toggled, this, [this](bool) { UpdatePreview(); });
	for (auto *c : {font_, border_, encoding_})
		connect(c, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { UpdatePreview(); });
	connect(font_->lineEdit(), &QLineEdit::editingFinished, this, [this] { UpdatePreview(); });
	connect(align_, &QButtonGroup::idClicked, this, [this](int) { UpdatePreview(); });
	connect(preview_text_, &QLineEdit::textChanged, this, [this](QString const &t) { preview_->SetText(t); });
	preview_->SetText(preview_text_->text());
	UpdatePreview();
}

AssStyle StyleEditorDialog::Style() const {
	AssStyle s = work_;
	s.name = name_->text().toStdString();
	s.font = font_->currentText().toStdString();
	s.fontsize = size_->value();
	s.bold = bold_->isChecked();
	s.italic = italic_->isChecked();
	s.underline = underline_->isChecked();
	s.strikeout = strikeout_->isChecked();
	s.primary = colors_[0]->color();
	s.secondary = colors_[1]->color();
	s.outline = colors_[2]->color();
	s.shadow = colors_[3]->color();
	for (int i = 0; i < 3; ++i) s.Margin[i] = margins_[i]->value();
	s.alignment = ControlToAlign(align_->checkedId());
	s.outline_w = outline_->value();
	s.shadow_w = shadow_->value();
	s.borderstyle = ControlToBorderStyle(border_->currentIndex());
	s.scalex = scale_x_->value();
	s.scaley = scale_y_->value();
	s.angle = angle_->value();
	s.spacing = spacing_->value();
	// "-1 - Auto-detect ..." / "128 - Shift_JIS": the number in front
	s.encoding = encoding_->currentText().section(" - ", 0, 0).toInt();
	return s;
}

void StyleEditorDialog::UpdatePreview() { preview_->SetStyle(Style()); }

void StyleEditorDialog::Apply(bool close) {
	AssStyle edited = Style();
	if (on_apply && !on_apply(edited)) return;
	work_ = edited;
	UpdatePreview();
	if (close) {
		QSettings().setValue("style_editor/preview_text", preview_text_->text());
		accept();
	}
}

int StyleEditorDialog::ControlToAlign(int n) {
	static const int map[9] = {7, 8, 9, 4, 5, 6, 1, 2, 3};
	return n >= 0 && n < 9 ? map[n] : 2;
}

int StyleEditorDialog::AlignToControl(int n) {
	switch (n) {
		case 7: return 0; case 8: return 1; case 9: return 2;
		case 4: return 3; case 5: return 4; case 6: return 5;
		case 1: return 6; case 2: return 7; case 3: return 8;
		default: return 7;
	}
}

int StyleEditorDialog::ControlToBorderStyle(int choice) {
	switch (choice) { case 1: return 3; case 2: return 4; default: return 1; }
}

int StyleEditorDialog::BorderStyleToControl(int border_style) {
	switch (border_style) { case 3: return 1; case 4: return 2; default: return 0; }
}

}
