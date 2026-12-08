#include "color_picker_dialog.h"

#include "i18n.h"

#include "colorspace.h"

#include <QApplication>
#include <QColorDialog>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QFrame>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace subbl_qt {

namespace {

constexpr int kSliderWidth = 10;   // Aegisub slider_width
constexpr int kAlphaBox = 5;       // Aegisub alpha_box_size
constexpr int kArrow = 4;          // spectrum_horz_vert_arrow_size
constexpr int kDropperRes = 11;    // wider than Aegisub's 7x7: the square mini screenshot
constexpr int kDropperMag = 8;
constexpr int kRecentCols = 8, kRecentRows = 4;
constexpr int kCustomCols = 8, kCustomRows = 6;   // as many as the basic colours
constexpr int kBasicCols = 8, kBasicRows = 6;

template <class T> T Mid(T a, T b, T c) { return std::max(a, std::min(b, c)); }
QColor ToQ(agi::Color c) { return QColor(c.r, c.g, c.b); }
QString Ass(agi::Color c) { return QString::fromStdString(c.GetAssOverrideFormatted()); }

void ChangeValue(QSpinBox *box, int value) {
	QSignalBlocker block(box);
	box->setValue(value);
}

QImage NewImage(int w, int h) { return QImage(w, h, QImage::Format_RGB888); }

template <class Func>
QImage MakeSlider(Func func) {
	QImage img = NewImage(kSliderWidth, 256);
	for (int y = 0; y < 256; ++y) {
		unsigned char rgb[3];
		func(y, rgb);
		uchar *line = img.scanLine(y);
		for (int x = 0; x < kSliderWidth; ++x) std::memcpy(line + x * 3, rgb, 3);
	}
	return img;
}

}

// ---- SpectrumControl ----

SpectrumControl::SpectrumControl(Direction direction, QSize size, QWidget *parent)
: QWidget(parent), direction_(direction) {
	int w = size.width() + 2, h = size.height() + 2;
	if (direction == Direction::Vert) w += kArrow + 1;
	setFixedSize(w, h);
	setFocusPolicy(Qt::NoFocus);
	image_ = NewImage(size.width(), size.height());
	image_.fill(Qt::black);
}

void SpectrumControl::SetXY(int x, int y) {
	if (x != x_ || y != y_) {
		x_ = x;
		y_ = y;
		update();
	}
}

void SpectrumControl::SetBackground(QImage const& image) {
	image_ = image;
	update();
}

void SpectrumControl::paintEvent(QPaintEvent *) {
	QPainter p(this);
	const int w = image_.width(), h = image_.height();
	p.fillRect(rect(), palette().window());
	p.drawImage(1, 1, image_);

	QPen inv(Qt::white, 3);
	inv.setCapStyle(Qt::FlatCap);
	p.setCompositionMode(QPainter::CompositionMode_Difference);
	p.setPen(inv);
	if (direction_ == Direction::HorzVert) {
		// a little cross
		p.drawLine(x_ - 4, y_ + 1, x_ + 7, y_ + 1);
		p.drawLine(x_ + 1, y_ - 4, x_ + 1, y_ + 7);
	}
	else {
		// a horizontal line across, an arrow pointing at the current value
		p.drawLine(1, y_ + 1, w + 1, y_ + 1);
	}
	p.setCompositionMode(QPainter::CompositionMode_SourceOver);

	if (direction_ == Direction::Vert) {
		p.setPen(Qt::NoPen);
		p.setBrush(palette().window());
		p.drawRect(QRect(w + 2, 0, kArrow + 1, h + 2 + kArrow));
		p.setBrush(Qt::black);
		const QPoint arrow[3] = {QPoint(w + 2, y_ + 1), QPoint(w + 2 + kArrow, y_ + 1 - kArrow),
		                         QPoint(w + 2 + kArrow, y_ + 1 + kArrow)};
		p.drawPolygon(arrow, 3);
	}

	// border around the spectrum
	QPen border(palette().windowText(), 1);
	border.setCapStyle(Qt::FlatCap);
	p.setPen(border);
	p.setBrush(Qt::NoBrush);
	p.drawRect(0, 0, w + 1, h + 1);
}

void SpectrumControl::Drag(QPoint pos) {
	// the 1px border around the control
	const int nx = Mid(0, pos.x() - 1, image_.width() - 1);
	const int ny = Mid(0, pos.y() - 1, image_.height() - 1);
	SetXY(nx, ny);
	if (on_change) on_change();
}

void SpectrumControl::mousePressEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton) return;
	setCursor(Qt::BlankCursor);
	Drag(e->position().toPoint());
}

void SpectrumControl::mouseMoveEvent(QMouseEvent *e) {
	if (e->buttons() & Qt::LeftButton) Drag(e->position().toPoint());
}

void SpectrumControl::mouseReleaseEvent(QMouseEvent *e) {
	if (e->button() == Qt::LeftButton) unsetCursor();
}

// ---- SwatchGrid ----

SwatchGrid::SwatchGrid(int cols, int rows, int cell, QWidget *parent)
: QWidget(parent), cols_(cols), rows_(rows), cell_(cell), colors_(static_cast<size_t>(cols * rows)), used_(cols * rows) {
	setFixedSize(cols * cell + 1, rows * cell + 1);
	setCursor(Qt::CrossCursor);
	setFocusPolicy(Qt::NoFocus);
}

void SwatchGrid::SetColors(std::vector<agi::Color> const& colors) {
	const int capacity = cols_ * rows_;
	colors_ = colors;
	used_ = std::min(static_cast<int>(colors.size()), capacity);
	colors_.resize(static_cast<size_t>(capacity));
	selected_ = -1;
	update();
}

void SwatchGrid::AddFirst(agi::Color color) {
	auto same = [&](agi::Color const& c) { return c.r == color.r && c.g == color.g && c.b == color.b; };
	auto end = colors_.begin() + used_;
	auto existing = std::find_if(colors_.begin(), end, same);
	if (existing != end)
		std::rotate(colors_.begin(), existing, existing + 1);
	else {
		colors_.insert(colors_.begin(), color);
		colors_.pop_back();
		used_ = std::min(used_ + 1, cols_ * rows_);
	}
	selected_ = -1;
	update();
}

void SwatchGrid::SetSelected(int index) {
	selected_ = index;
	update();
}

void SwatchGrid::SetCell(int index, agi::Color color) {
	if (index < 0 || index >= static_cast<int>(colors_.size())) return;
	colors_[static_cast<size_t>(index)] = color;
	used_ = std::max(used_, index + 1);
	update();
}

QRect SwatchGrid::CellRect(int index) const {
	return QRect((index % cols_) * cell_, (index / cols_) * cell_, cell_, cell_);
}

void SwatchGrid::paintEvent(QPaintEvent *) {
	QPainter p(this);
	for (int i = 0; i < static_cast<int>(colors_.size()); ++i) {
		QRect r = CellRect(i).adjusted(1, 1, 0, 0);
		p.setBrush(Qt::NoBrush);
		p.setPen(palette().color(QPalette::Mid));
		if (i < used_) {
			p.fillRect(r.adjusted(1, 1, -1, -1), ToQ(colors_[static_cast<size_t>(i)]));
			p.drawRect(r.adjusted(0, 0, -1, -1));
		}
		else
			p.drawRect(r.adjusted(0, 0, -1, -1));   // an empty slot
		if (i == selected_) {
			p.setPen(QPen(palette().color(QPalette::WindowText), 2));
			p.drawRect(r.adjusted(1, 1, -2, -2));
		}
	}
}

void SwatchGrid::mousePressEvent(QMouseEvent *e) {
	const QPoint pos = e->position().toPoint();
	if (pos.x() < 0 || pos.y() < 0) return;
	const int cx = pos.x() / cell_, cy = pos.y() / cell_;
	if (cx >= cols_ || cy >= rows_) return;
	const int i = cols_ * cy + cx;
	if (i < used_ && on_pick) on_pick(colors_[static_cast<size_t>(i)], i);
}

// ---- ScreenDropper ----

ScreenDropper::ScreenDropper(int resolution, int magnification, QWidget *parent)
: QWidget(parent), res_(resolution), mag_(magnification) {
	setFixedSize(resolution * magnification + 2, resolution * magnification + 2);
	setCursor(Qt::CrossCursor);
	setFocusPolicy(Qt::NoFocus);
	capture_ = NewImage(resolution * magnification, resolution * magnification);
	capture_.fill(Qt::white);
}

void ScreenDropper::SetCapture(QImage const& image) {
	capture_ = image.convertToFormat(QImage::Format_RGB888);
	capture_.setDevicePixelRatio(1.0);
	update();
}

void ScreenDropper::DropFromScreenXY(QPoint global) {
	QScreen *screen = QGuiApplication::screenAt(global);
	if (!screen) screen = QGuiApplication::primaryScreen();
	if (!screen) return;
	const QPoint local = global - screen->geometry().topLeft();
	QPixmap shot = screen->grabWindow(0, local.x() - res_ / 2, local.y() - res_ / 2, res_, res_);
	if (shot.isNull()) return;
	capture_ = shot.toImage().convertToFormat(QImage::Format_RGB888)
		.scaled(res_ * mag_, res_ * mag_, Qt::IgnoreAspectRatio, Qt::FastTransformation);
	// the screenshot has the screen's device pixel ratio; the magnified picture is in widget pixels
	capture_.setDevicePixelRatio(1.0);
	update();
}

void ScreenDropper::paintEvent(QPaintEvent *) {
	QPainter p(this);
	p.drawImage(1, 1, capture_);
	p.setPen(palette().color(QPalette::Mid));
	p.drawRect(0, 0, width() - 1, height() - 1);
}

void ScreenDropper::mousePressEvent(QMouseEvent *e) {
	const int x = e->position().toPoint().x() - 1, y = e->position().toPoint().y() - 1;
	if (x < 0 || y < 0 || x >= capture_.width() || y >= capture_.height()) return;
	const QColor c = capture_.pixelColor(x, y);
	if (on_pick) on_pick(agi::Color(c.red(), c.green(), c.blue(), 0));
}

// ---- EyedropperIcon ----

EyedropperIcon::EyedropperIcon(ScreenDropper *target, QWidget *parent) : QWidget(parent), target_(target) {
	setFixedSize(30, 30);
	setMouseTracking(true);
	setFocusPolicy(Qt::StrongFocus);
	setToolTip(T("Drag over the screen, or click, move and click, to take a mini screenshot; then click a pixel of it to pick its colour"));
}

void EyedropperIcon::paintEvent(QPaintEvent *) {
	QPainter p(this);
	// a raised frame like Aegisub's wxRAISED_BORDER static bitmap
	p.setPen(palette().color(QPalette::Light));
	p.drawLine(0, 0, width() - 1, 0);
	p.drawLine(0, 0, 0, height() - 1);
	p.setPen(palette().color(QPalette::Dark));
	p.drawLine(0, height() - 1, width() - 1, height() - 1);
	p.drawLine(width() - 1, 0, width() - 1, height() - 1);
	if (grabbing_) return;   // blank while it is held, like Aegisub
	// a pipette
	p.setRenderHint(QPainter::Antialiasing);
	p.translate(width() / 2.0, height() / 2.0);
	p.rotate(45);
	p.setPen(QPen(palette().color(QPalette::WindowText), 1.2));
	p.setBrush(QColor(200, 220, 255));
	p.drawRoundedRect(QRectF(-3, -9, 6, 13), 2, 2);   // glass
	p.setBrush(palette().color(QPalette::WindowText));
	p.drawRect(QRectF(-5, -11, 10, 3));               // bulb holder
	p.drawLine(QPointF(0, 4), QPointF(0, 9));         // tip
}

void EyedropperIcon::keyPressEvent(QKeyEvent *e) {
	// Escape interrupts the picking (the dialog stays open)
	if (e->key() == Qt::Key_Escape && grabbing_) {
		Release();
		e->accept();
		return;
	}
	QWidget::keyPressEvent(e);
}

void EyedropperIcon::mousePressEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton) return;
	if (!grabbing_) {
		grabMouse(Qt::CrossCursor);
		grabKeyboard();
		grabbing_ = true;
		grab_point_ = e->position().toPoint();
		is_grabbed_ = false;
		update();
	}
	target_->DropFromScreenXY(e->globalPosition().toPoint());
}

void EyedropperIcon::mouseMoveEvent(QMouseEvent *e) {
	if (grabbing_) target_->DropFromScreenXY(e->globalPosition().toPoint());
}

void EyedropperIcon::mouseReleaseEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton || !grabbing_) return;
	const QPoint diff = e->position().toPoint() - grab_point_;
	// either click the pipette (then move and click again) or drag it
	if (is_grabbed_ || std::abs(diff.x()) + std::abs(diff.y()) > 7)
		Release();
	else
		is_grabbed_ = true;
	if (grabbing_) target_->DropFromScreenXY(e->globalPosition().toPoint());
}

void EyedropperIcon::Release() {
	releaseKeyboard();
	releaseMouse();
	grabbing_ = false;
	is_grabbed_ = false;
	update();
}

// ---- ColorPickerDialog ----

std::vector<agi::Color> ColorPickerDialog::RecentColors() {
	QSettings s;
	QStringList list = s.contains("colorpicker/recent") ? s.value("colorpicker/recent").toStringList()
		: QStringList{"&H000000&", "&H0000FF&", "&H00FFFF&", "&H00FF00&", "&HFFFF00&", "&HFF0000&", "&HFF00FF&", "&HFFFFFF&"};
	std::vector<agi::Color> out;
	for (auto const& c : list) out.emplace_back(c.toStdString());
	return out;
}

ColorPickerDialog::ColorPickerDialog(agi::Color initial, bool alpha, QWidget *parent)
: QDialog(parent), cur_(initial), original_(initial), alpha_(alpha) {
	setWindowTitle(T("Select Color"));
	setObjectName("colorPicker");

	for (int i = 0; i < 3; ++i)
		rgb_slider_[i] = MakeSlider([i](int y, unsigned char *rgb) { std::memset(rgb, 0, 3); rgb[i] = static_cast<unsigned char>(y); });
	hsl_slider_ = MakeSlider([](int y, unsigned char *rgb) { std::memset(rgb, y, 3); });
	hsv_slider_ = MakeSlider([](int y, unsigned char *rgb) { hsv_to_rgb(y, 255, 255, rgb, rgb + 1, rgb + 2); });

	// Color spectrum
	auto *spectrum_box = new QGroupBox(T("Color spectrum"));
	spectrum_ = new SpectrumControl(SpectrumControl::Direction::HorzVert, QSize(256, 256), spectrum_box);
	slider_ = new SpectrumControl(SpectrumControl::Direction::Vert, QSize(kSliderWidth, 256), spectrum_box);
	alpha_slider_ = new SpectrumControl(SpectrumControl::Direction::Vert, QSize(kSliderWidth, 256), spectrum_box);
	spectrum_->setObjectName("spectrum");
	slider_->setObjectName("slider");
	alpha_slider_->setObjectName("alphaSlider");
	mode_ = new QComboBox(spectrum_box);
	mode_->setObjectName("spectrumMode");
	mode_->addItems({T("RGB/R"), T("RGB/G"), T("RGB/B"), T("HSL/L"), T("HSV/H")});
	auto *preview = new QFrame(spectrum_box);
	preview->setFixedSize(40, 40);
	preview->setFrameShape(QFrame::StyledPanel);
	preview->setObjectName("preview");
	preview_ = preview;

	auto *spec_top = new QHBoxLayout;
	spec_top->addWidget(new QLabel(T("Spectrum mode:")));
	spec_top->addWidget(mode_);
	spec_top->addStretch(1);
	spec_top->addWidget(preview);
	auto *spec_row = new QHBoxLayout;
	spec_row->setSpacing(5);
	spec_row->addWidget(spectrum_);
	spec_row->addWidget(slider_);
	spec_row->addWidget(alpha_slider_);
	spec_row->addStretch(1);
	auto *spectrum_lay = new QVBoxLayout(spectrum_box);
	spectrum_lay->addLayout(spec_top);
	spectrum_lay->addLayout(spec_row);
	spectrum_lay->addStretch(1);

	// RGB / HSL / HSV inputs
	auto spin = [this](QWidget *parent, QString const& name) {
		auto *b = new QSpinBox(parent);
		b->setRange(0, 255);
		b->setObjectName(name);
		return b;
	};
	auto grid = [](QWidget *parent, QStringList const& labels, QList<QWidget *> const& inputs) {
		auto *g = new QGridLayout;
		g->setHorizontalSpacing(5);
		g->setVerticalSpacing(5);
		for (int i = 0; i < labels.size(); ++i) {
			g->addWidget(new QLabel(labels[i], parent), i, 0, Qt::AlignLeft | Qt::AlignVCenter);
			g->addWidget(inputs[i], i, 1);
		}
		g->setColumnStretch(0, 1);
		return g;
	};
	auto *rgb_box = new QGroupBox(T("RGB color"));
	auto *hsl_box = new QGroupBox(T("HSL color"));
	auto *hsv_box = new QGroupBox(T("HSV color"));
	const char *rgb_names[3] = {"red", "green", "blue"}, *hsl_names[3] = {"hslHue", "hslSat", "hslLum"},
	           *hsv_names[3] = {"hsvHue", "hsvSat", "hsvValue"};
	for (int i = 0; i < 3; ++i) {
		rgb_[i] = spin(rgb_box, rgb_names[i]);
		hsl_[i] = spin(hsl_box, hsl_names[i]);
		hsv_[i] = spin(hsv_box, hsv_names[i]);
	}
	ass_ = new QLineEdit(rgb_box);
	ass_->setObjectName("assColor");
	html_ = new QLineEdit(rgb_box);
	html_->setObjectName("htmlColor");
	ass_->setMinimumWidth(fontMetrics().horizontalAdvance("&H000000&") + 20);
	html_->setMinimumWidth(ass_->minimumWidth());
	alpha_in_ = spin(rgb_box, "alpha");
	auto *alpha_label = new QLabel(T("Alpha:"), rgb_box);

	auto *rgb_lay = new QHBoxLayout(rgb_box);
	rgb_lay->addLayout(grid(rgb_box, {T("Red:"), T("Green:"), T("Blue:")}, {rgb_[0], rgb_[1], rgb_[2]}), 1);
	auto *ass_grid = new QGridLayout;
	ass_grid->setHorizontalSpacing(5);
	ass_grid->setVerticalSpacing(5);
	ass_grid->addWidget(new QLabel("ASS:", rgb_box), 0, 0);
	ass_grid->addWidget(ass_, 0, 1);
	ass_grid->addWidget(new QLabel("HTML:", rgb_box), 1, 0);
	ass_grid->addWidget(html_, 1, 1);
	ass_grid->addWidget(alpha_label, 2, 0);
	ass_grid->addWidget(alpha_in_, 2, 1);
	ass_grid->setColumnStretch(0, 1);
	rgb_lay->addLayout(ass_grid, 0);
	auto *hsl_lay = new QVBoxLayout(hsl_box);
	hsl_lay->addLayout(grid(hsl_box, {T("Hue:"), T("Sat.:"), T("Lum.:")}, {hsl_[0], hsl_[1], hsl_[2]}));
	auto *hsv_lay = new QVBoxLayout(hsv_box);
	hsv_lay->addLayout(grid(hsv_box, {T("Hue:"), T("Sat.:"), T("Value:")}, {hsv_[0], hsv_[1], hsv_[2]}));
	auto *hsx = new QHBoxLayout;
	hsx->addWidget(hsl_box);
	hsx->addWidget(hsv_box);
	if (!alpha) {
		alpha_slider_->hide();
		alpha_in_->hide();
		alpha_label->hide();
	}

	// Screen picker and recent colours
	dropper_ = new ScreenDropper(kDropperRes, kDropperMag, this);
	dropper_->setObjectName("screenDropper");
	auto *icon = new EyedropperIcon(dropper_, this);
	icon->setObjectName("eyedropper");
	eyedropper_ = icon;
	auto *recent_box = new QGroupBox(T("Recent colors"));
	recent_ = new SwatchGrid(kRecentCols, kRecentRows, 24, recent_box);
	recent_->setObjectName("recentColors");
	recent_->SetColors(RecentColors());
	auto *recent_lay = new QHBoxLayout(recent_box);
	recent_lay->addWidget(recent_);
	auto *pick_row = new QHBoxLayout;
	pick_row->addStretch(1);
	auto *icon_col = new QVBoxLayout;
	icon_col->addWidget(icon);
	icon_col->addStretch(1);
	pick_row->addLayout(icon_col);
	pick_row->addWidget(dropper_);
	pick_row->addStretch(1);

	auto *input_col = new QVBoxLayout;
	input_col->addWidget(rgb_box);
	input_col->addLayout(hsx);
	input_col->addLayout(pick_row);
	input_col->addStretch(1);

	// Basic and custom colours (QColorDialog's sections)
	auto *basic_box = new QGroupBox(T("Basic colors"));
	basic_ = new SwatchGrid(kBasicCols, kBasicRows, 24, basic_box);
	basic_->setObjectName("basicColors");
	{
		std::vector<agi::Color> basics;
		for (int i = 0; i < kBasicCols * kBasicRows; ++i) {
			QColor c = QColorDialog::standardColor(i);
			basics.emplace_back(c.red(), c.green(), c.blue(), 0);
		}
		basic_->SetColors(basics);
	}
	auto *basic_lay = new QHBoxLayout(basic_box);
	basic_lay->addWidget(basic_);
	auto *custom_box = new QGroupBox(T("Custom colors"));
	custom_ = new SwatchGrid(kCustomCols, kCustomRows, 24, custom_box);
	custom_->setObjectName("customColors");
	{
		std::vector<agi::Color> customs(static_cast<size_t>(kCustomCols * kCustomRows), agi::Color(255, 255, 255, 0));
		QStringList saved = QSettings().value("colorpicker/custom").toStringList();
		for (int i = 0; i < saved.size() && i < static_cast<int>(customs.size()); ++i)
			customs[static_cast<size_t>(i)] = agi::Color(saved[i].toStdString());
		custom_->SetColors(customs);
		next_custom_ = QSettings().value("colorpicker/custom_next", 0).toInt() % (kCustomCols * kCustomRows);
	}
	add_custom_ = new QPushButton(T("&Add to Custom Colors"), this);
	add_custom_->setObjectName("addCustom");
	add_custom_->setAutoDefault(false);
	auto *custom_lay = new QHBoxLayout(custom_box);
	custom_lay->addWidget(custom_);
	auto *custom_col = new QVBoxLayout;   // the button sits under the Custom colors section
	custom_col->addWidget(custom_box);
	custom_col->addWidget(add_custom_);
	custom_col->addStretch(1);

	auto *lists = new QHBoxLayout;
	lists->addWidget(basic_box, 0, Qt::AlignTop);
	lists->addLayout(custom_col);
	lists->addWidget(recent_box, 0, Qt::AlignTop);
	lists->addStretch(1);

	ok_ = new QPushButton(T("OK"), this);
	cancel_ = new QPushButton(T("Cancel"), this);
	for (auto *b : {ok_, cancel_}) b->setAutoDefault(false);
	ok_->setObjectName("ok");
	cancel_->setObjectName("cancel");
	auto *buttons = new QHBoxLayout;
	buttons->addStretch(1);
	buttons->addWidget(ok_);
	buttons->addWidget(cancel_);

	auto *top = new QHBoxLayout;
	top->addWidget(spectrum_box, 0, Qt::AlignTop);
	top->addLayout(input_col, 1);
	auto *main = new QVBoxLayout(this);
	main->addLayout(top);
	main->addLayout(lists);
	main->addLayout(buttons);
	setSizeGripEnabled(false);

	// Fill
	const int saved_mode = QSettings().value("colorpicker/mode", 4).toInt();
	mode_->setCurrentIndex(saved_mode < 0 || saved_mode > 4 ? 3 : saved_mode);
	SetColor(initial);

	for (int i = 0; i < 3; ++i) {
		connect(rgb_[i], QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { UpdateFromRGB(true); });
		connect(hsl_[i], QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { UpdateFromHSL(true); });
		connect(hsv_[i], QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { UpdateFromHSV(true); });
	}
	connect(ass_, &QLineEdit::textChanged, this, [this](QString const&) { UpdateFromAss(); });
	connect(html_, &QLineEdit::textChanged, this, [this](QString const&) { UpdateFromHtml(); });
	connect(alpha_in_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { UpdateFromAlpha(); });
	connect(mode_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { OnChangeMode(); });
	spectrum_->on_change = [this] { OnSpectrumChange(); };
	slider_->on_change = [this] { OnSliderChange(); };
	alpha_slider_->on_change = [this] { OnAlphaSliderChange(); };
	for (SwatchGrid *g : {recent_, basic_, custom_})
		g->on_pick = [this, g](agi::Color c, int index) {
			OnPickColor(c);
			g->SetSelected(index);   // only the clicked cell is marked, in one list
		};
	dropper_->on_pick = [this](agi::Color c) { OnPickColor(c); };
	connect(add_custom_, &QPushButton::clicked, this, [this] {
		custom_->SetCell(next_custom_, agi::Color(cur_.r, cur_.g, cur_.b, 0));
		next_custom_ = (next_custom_ + 1) % (kCustomCols * kCustomRows);
		QStringList list;
		for (auto const& c : custom_->Colors()) list << Ass(c);
		QSettings s;
		s.setValue("colorpicker/custom", list);
		s.setValue("colorpicker/custom_next", next_custom_);
	});
	connect(ok_, &QPushButton::clicked, this, [this] { accept(); });
	connect(cancel_, &QPushButton::clicked, this, [this] { reject(); });
}

void ColorPickerDialog::Report() {
	for (SwatchGrid *g : {recent_, basic_, custom_}) g->SetSelected(-1);
	if (on_change) on_change(cur_);
}

void ColorPickerDialog::SetColor(agi::Color color) {
	ChangeValue(alpha_in_, color.a);
	alpha_slider_->SetXY(0, color.a);
	cur_.a = color.a;
	SetRGB(color);
	spectrum_dirty_ = true;
	UpdateFromRGB();
}

void ColorPickerDialog::SetRGB(agi::Color color) {
	ChangeValue(rgb_[0], color.r);
	ChangeValue(rgb_[1], color.g);
	ChangeValue(rgb_[2], color.b);
	color.a = cur_.a;
	cur_ = color;
}

void ColorPickerDialog::SetHSL(unsigned char r, unsigned char g, unsigned char b) {
	unsigned char h, s, l;
	rgb_to_hsl(r, g, b, &h, &s, &l);
	ChangeValue(hsl_[0], h);
	ChangeValue(hsl_[1], s);
	ChangeValue(hsl_[2], l);
}

void ColorPickerDialog::SetHSV(unsigned char r, unsigned char g, unsigned char b) {
	unsigned char h, s, v;
	rgb_to_hsv(r, g, b, &h, &s, &v);
	ChangeValue(hsv_[0], h);
	ChangeValue(hsv_[1], s);
	ChangeValue(hsv_[2], v);
}

void ColorPickerDialog::UpdateFromRGB(bool dirty) {
	const unsigned char r = static_cast<unsigned char>(rgb_[0]->value());
	const unsigned char g = static_cast<unsigned char>(rgb_[1]->value());
	const unsigned char b = static_cast<unsigned char>(rgb_[2]->value());
	SetHSL(r, g, b);
	SetHSV(r, g, b);
	cur_ = agi::Color(r, g, b, cur_.a);
	{
		QSignalBlocker b1(ass_), b2(html_);
		ass_->setText(Ass(cur_));
		html_->setText(QString::fromStdString(cur_.GetHexFormatted()));
	}
	if (dirty) spectrum_dirty_ = true;
	UpdateSpectrumDisplay();
}

void ColorPickerDialog::UpdateFromHSL(bool dirty) {
	unsigned char r, g, b;
	hsl_to_rgb(hsl_[0]->value(), hsl_[1]->value(), hsl_[2]->value(), &r, &g, &b);
	SetRGB(agi::Color(r, g, b));
	SetHSV(r, g, b);
	{
		QSignalBlocker b1(ass_), b2(html_);
		ass_->setText(Ass(cur_));
		html_->setText(QString::fromStdString(cur_.GetHexFormatted()));
	}
	if (dirty) spectrum_dirty_ = true;
	UpdateSpectrumDisplay();
}

void ColorPickerDialog::UpdateFromHSV(bool dirty) {
	unsigned char r, g, b;
	hsv_to_rgb(hsv_[0]->value(), hsv_[1]->value(), hsv_[2]->value(), &r, &g, &b);
	SetRGB(agi::Color(r, g, b));
	SetHSL(r, g, b);
	{
		QSignalBlocker b1(ass_), b2(html_);
		ass_->setText(Ass(cur_));
		html_->setText(QString::fromStdString(cur_.GetHexFormatted()));
	}
	if (dirty) spectrum_dirty_ = true;
	UpdateSpectrumDisplay();
}

void ColorPickerDialog::UpdateFromAss() {
	agi::Color color(ass_->text().toStdString());
	SetRGB(color);
	SetHSL(color.r, color.g, color.b);
	SetHSV(color.r, color.g, color.b);
	{
		QSignalBlocker b(html_);
		html_->setText(QString::fromStdString(cur_.GetHexFormatted()));
	}
	spectrum_dirty_ = true;
	UpdateSpectrumDisplay();
}

void ColorPickerDialog::UpdateFromHtml() {
	agi::Color color(html_->text().toStdString());
	SetRGB(color);
	SetHSL(color.r, color.g, color.b);
	SetHSV(color.r, color.g, color.b);
	{
		QSignalBlocker b(ass_);
		ass_->setText(Ass(cur_));
	}
	spectrum_dirty_ = true;
	UpdateSpectrumDisplay();
}

void ColorPickerDialog::UpdateFromAlpha() {
	cur_.a = static_cast<unsigned char>(alpha_in_->value());
	alpha_slider_->SetXY(0, cur_.a);
	Report();
}

QImage ColorPickerDialog::MakeSpectrum(int mode) const {
	QImage img = NewImage(256, 256);
	auto put = [&img](int y, int x, int r, int g, int b) {
		uchar *p = img.scanLine(y) + x * 3;
		p[0] = static_cast<uchar>(r);
		p[1] = static_cast<uchar>(g);
		p[2] = static_cast<uchar>(b);
	};
	switch (mode) {
	case 0:   // y: g, x: b
		for (int g = 0; g < 256; ++g) for (int b = 0; b < 256; ++b) put(g, b, cur_.r, g, b);
		break;
	case 1:   // y: r, x: b
		for (int r = 0; r < 256; ++r) for (int b = 0; b < 256; ++b) put(r, b, r, cur_.g, b);
		break;
	case 2:   // y: r, x: g
		for (int r = 0; r < 256; ++r) for (int g = 0; g < 256; ++g) put(r, g, r, g, cur_.b);
		break;
	case 3: {
		const int l = hsl_[2]->value();
		for (int h = 0; h < 256; ++h) {
			unsigned char mr, mg, mb;
			hsl_to_rgb(h, 255, l, &mr, &mg, &mb);
			for (int s = 0; s < 256; ++s)
				put(h, s, mr * s / 256 + (255 - s) * l / 256, mg * s / 256 + (255 - s) * l / 256,
				    mb * s / 256 + (255 - s) * l / 256);
		}
		break;
	}
	default: {
		const int h = hsv_[0]->value();
		unsigned char mr, mg, mb;
		hsv_to_rgb(h, 255, 255, &mr, &mg, &mb);
		for (int v = 0; v < 256; ++v) {
			const int rr = (255 - mr) * v / 256, rg = (255 - mg) * v / 256, rb = (255 - mb) * v / 256;
			for (int s = 0; s < 256; ++s)
				put(v, s, 255 - rr * s / 256 - (255 - v), 255 - rg * s / 256 - (255 - v), 255 - rb * s / 256 - (255 - v));
		}
		break;
	}
	}
	return img;
}

void ColorPickerDialog::UpdateSpectrumDisplay() {
	const int i = mode_->currentIndex();
	if (spectrum_dirty_) spectrum_->SetBackground(MakeSpectrum(i));
	switch (i) {
	case 0: case 1: case 2:
		slider_->SetBackground(rgb_slider_[i]);
		slider_->SetXY(0, rgb_[i]->value());
		spectrum_->SetXY(rgb_[2 - (i == 2)]->value(), rgb_[i == 0]->value());
		break;
	case 3:
		slider_->SetBackground(hsl_slider_);
		slider_->SetXY(0, hsl_[2]->value());
		spectrum_->SetXY(hsl_[1]->value(), hsl_[0]->value());
		break;
	default:
		slider_->SetBackground(hsv_slider_);
		slider_->SetXY(0, hsv_[0]->value());
		spectrum_->SetXY(hsv_[1]->value(), hsv_[2]->value());
		break;
	}
	spectrum_dirty_ = false;

	preview_->setStyleSheet(QString("QFrame#preview { background-color: rgb(%1,%2,%3); }")
	                        .arg(cur_.r).arg(cur_.g).arg(cur_.b));

	QImage alpha_img = NewImage(kSliderWidth, 256);
	for (int y = 0; y < 256; ++y) {
		const unsigned char inv_y = static_cast<unsigned char>(0xFF - y);
		unsigned char box[2] = {static_cast<unsigned char>(0x66 - inv_y * 0x66 / 0xFF),
		                        static_cast<unsigned char>(0x99 - inv_y * 0x99 / 0xFF)};
		if ((y / kAlphaBox) & 1) std::swap(box[0], box[1]);
		uchar *line = alpha_img.scanLine(y);
		for (int x = 0; x < kSliderWidth; ++x) {
			const int k = x / kAlphaBox;
			line[x * 3 + 0] = static_cast<uchar>(cur_.r * inv_y / 0xFF + box[k]);
			line[x * 3 + 1] = static_cast<uchar>(cur_.g * inv_y / 0xFF + box[k]);
			line[x * 3 + 2] = static_cast<uchar>(cur_.b * inv_y / 0xFF + box[k]);
		}
	}
	alpha_slider_->SetBackground(alpha_img);
	Report();
}

void ColorPickerDialog::OnSpectrumChange() {
	const int i = mode_->currentIndex();
	switch (i) {
	case 0: case 1: case 2:
		ChangeValue(rgb_[2 - (i == 2)], spectrum_->X());
		ChangeValue(rgb_[i == 0], spectrum_->Y());
		UpdateFromRGB(false);
		break;
	case 3:
		ChangeValue(hsl_[1], spectrum_->X());
		ChangeValue(hsl_[0], spectrum_->Y());
		UpdateFromHSL(false);
		break;
	default:
		ChangeValue(hsv_[1], spectrum_->X());
		ChangeValue(hsv_[2], spectrum_->Y());
		UpdateFromHSV(false);
		break;
	}
}

void ColorPickerDialog::OnSliderChange() {
	spectrum_dirty_ = true;
	const int i = mode_->currentIndex();
	switch (i) {
	case 0: case 1: case 2:
		ChangeValue(rgb_[i], slider_->Y());
		UpdateFromRGB(false);
		break;
	case 3:
		ChangeValue(hsl_[2], slider_->Y());
		UpdateFromHSL(false);
		break;
	default:
		ChangeValue(hsv_[0], slider_->Y());
		UpdateFromHSV(false);
		break;
	}
}

void ColorPickerDialog::OnAlphaSliderChange() {
	ChangeValue(alpha_in_, alpha_slider_->Y());
	cur_.a = static_cast<unsigned char>(alpha_slider_->Y());
	Report();
}

void ColorPickerDialog::OnPickColor(agi::Color color) {
	color.a = cur_.a;
	SetColor(color);
}

void ColorPickerDialog::OnChangeMode() {
	spectrum_dirty_ = true;
	QSettings().setValue("colorpicker/mode", mode_->currentIndex());
	UpdateSpectrumDisplay();
}

void ColorPickerDialog::done(int result) {
	const bool ok = result == QDialog::Accepted;
	if (ok) {
		recent_->AddFirst(agi::Color(cur_.r, cur_.g, cur_.b, 0));
		QStringList list;
		for (auto const& c : recent_->Colors()) list << Ass(c);
		QSettings().setValue("colorpicker/recent", list);
	}
	else {
		cur_ = original_;
		if (on_change) on_change(original_);
	}
	if (on_finished) on_finished(ok, cur_);
	QDialog::done(result);
}

}
