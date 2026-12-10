#include "options_dialog.h"

#include "i18n.h"

#include <algorithm>

#include <QCheckBox>
#include <QPushButton>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QListWidget>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace subbl_qt {

OptionsDialog::OptionsDialog(int scroll_step, bool soft_line_break, QWidget *parent) : QDialog(parent) {
	setWindowTitle(T("Options"));
	setObjectName("optionsDialog");

	auto *pages = new QListWidget;
	pages->setObjectName("optionsPages");
	pages->addItem(T("Interface"));
	pages->setMaximumWidth(160);

	scroll_ = new QSpinBox;
	scroll_->setObjectName("scrollSpeed");
	scroll_->setRange(20, 2000);
	scroll_->setSingleStep(20);
	scroll_->setSuffix(" px");
	scroll_->setValue(scroll_step);
	scroll_->setToolTip(T("How far the screen scrolls for one step of the mouse wheel"));

	hide_char_ = new QLineEdit;
	hide_char_->setObjectName("hideOverridesChar");
	hide_char_->setMaxLength(8);
	hide_char_->setToolTip(T("What Simplify Tags shows in place of a block of override tags"));

	auto *interface_page = new QWidget;
	auto *form = new QFormLayout(interface_page);
	form->addRow(T("Screen scroll speed (per mouse wheel step)"), scroll_);
	form->addRow(T("Hide overrides symbol"), hide_char_);
	autosave_ = new QSpinBox;
	autosave_->setObjectName("autosaveSeconds");
	autosave_->setRange(0, 3600);
	autosave_->setSuffix(" s");
	autosave_->setSpecialValueText(T("off"));
	autosave_->setToolTip(T("Seconds between the automatic copies of the project"));
	form->addRow(T("Save a copy automatically every"), autosave_);

	// Aegisub option "Subtitle/Edit Box/Soft Line Break".
	soft_ = new QCheckBox(T("Shift+Enter adds \\n"));
	soft_->setObjectName("softLineBreak");
	soft_->setChecked(soft_line_break);
	form->addRow(soft_);

	// The Screen page (Aegisub's Video page, in its order and with its group boxes).
	auto *screen_page = new QWidget;
	auto *screen_layout = new QVBoxLayout(screen_page);
	auto *options_group = new QGroupBox(T("Options"));
	auto *screen_form = new QFormLayout(options_group);
	screen_layout->addWidget(options_group);

	// Aegisub option "Video/Slider/Show Keyframes": the slider is the page slider here.
	slider_pages_ = new QCheckBox(T("Show pages in slider"));
	slider_pages_->setObjectName("showPagesInSlider");
	slider_pages_->setChecked(kDefaultShowPagesInSlider);
	screen_form->addRow(slider_pages_);

	// Aegisub option "Tool/Visual/Autohide".
	autohide_ = new QCheckBox(T("Only show visual tools when mouse is over screen"));
	autohide_->setObjectName("visualToolsAutohide");
	autohide_->setChecked(kDefaultVisualToolsAutohide);
	screen_form->addRow(autohide_);

	static const char *const kWheelLabels[3] = {"Scrolling on the screen", "Ctrl+Scrolling on the screen", "Shift+Scrolling on the screen"};
	static const char *const kWheelNames[] = {"Resizes the screen", "Resizes the screen (reversed)", "Zooms the screen", "Zooms the screen (reversed)",
	                                         "Pans the screen", "Pans the screen (X/Y swapped)", "Does nothing", "Scrolls the pages", "Scrolls the pages horizontally"};
	for (int i = 0; i < 3; ++i) {
		wheel_[i] = new QComboBox;
		wheel_[i]->setObjectName(QString("wheelAction%1").arg(i));
		for (int a = 0; a < 9; ++a) wheel_[i]->addItem(T(kWheelNames[a]), a);
		wheel_[i]->setCurrentIndex(kDefaultWheel[i]);
		screen_form->addRow(T(kWheelLabels[i]), wheel_[i]);
	}
	zoom_ = new QComboBox;
	zoom_->setObjectName("defaultZoom");
	for (int i = 1; i <= 24; ++i) zoom_->addItem(QString::number(i * 12.5, 'g', 4) + "%");
	zoom_->setCurrentIndex(kDefaultZoomIndex);
	screen_form->addRow(T("Default Zoom"), zoom_);
	fit_ = new QCheckBox(T("Aligning the widest image to the screen automatically"));
	fit_->setObjectName("fitWidest");
	fit_->setChecked(true);
	fit_->setToolTip(T("Zooms the images out so the widest image fits the screen, and keeps it that way when the screen size changes. Zooming with the mouse wheel pauses it until Reset Screen Pan."));
	screen_form->addRow(fit_);
	// Screen width and height (pixels at 50% zoom) with a reset button each.
	auto make_size = [&](QSpinBox *&spin, QPushButton *&reset, const char *name, int value, int default_value, QString const &label) {
		spin = new QSpinBox;
		spin->setObjectName(name);
		spin->setRange(100, 20000);
		spin->setSingleStep(10);
		spin->setSuffix(" px");
		spin->setValue(value);
		spin->setToolTip(T("Size of the screen at 50% zoom. The screen keeps the aspect ratio of width and height."));
		reset = new QPushButton(T("Reset"));
		reset->setObjectName(QString(name) + "Reset");
		QSpinBox *target = spin;
		connect(reset, &QPushButton::clicked, this, [target, default_value] { target->setValue(default_value); });
		auto *row = new QHBoxLayout;
		row->addWidget(spin, 1);
		row->addWidget(reset);
		screen_form->addRow(label, row);
	};
	make_size(width_, width_reset_, "screenWidth", kDefaultScreenWidth, kDefaultScreenWidth, T("Screen width"));
	make_size(height_, height_reset_, "screenHeight", kDefaultScreenHeight, kDefaultScreenHeight, T("Screen height"));

	// Aegisub option "Path/Screenshot" (a read-only drop-down of the path tokens, as in Aegisub).
	screenshot_ = new QComboBox;
	screenshot_->setObjectName("screenshotPath");
	for (const char *token : {"?pages", "?script", "."}) screenshot_->addItem(QString::fromLatin1(token));
	screenshot_->setCurrentIndex(0);
	screenshot_->setToolTip(T("Where Save PNG snapshot writes: the folder of the page image, the folder of the project, or the current folder"));
	connect(screenshot_, QOverload<int>::of(&QComboBox::activated), this, [this](int) { screenshot_touched_ = true; });
	screen_form->addRow(T("Screenshot save path"), screenshot_);

	// Aegisub's Layout Resolution and YCbCr Matrix sections are not here: the renderer drops LayoutResX/Y,
	// and a page image carries no colour matrix, so none of those options could change anything
	// (requirements section 13). Both script headers stay in Script > Properties.
	screen_layout->addStretch(1);

	auto *stack = new QStackedWidget;
	stack->addWidget(interface_page);
	stack->addWidget(screen_page);
	pages->addItem(T("Screen"));
	pages->setCurrentRow(0);
	connect(pages, &QListWidget::currentRowChanged, stack, &QStackedWidget::setCurrentIndex);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *row = new QHBoxLayout;
	row->addWidget(pages);
	row->addWidget(stack, 1);
	auto *layout = new QVBoxLayout(this);
	layout->addLayout(row, 1);
	layout->addWidget(buttons);
}

int OptionsDialog::ScrollStep() const { return scroll_->value(); }
void OptionsDialog::SetWheelAction(int which, int action) {
	const int i = wheel_[which]->findData(action);
	if (i >= 0) wheel_[which]->setCurrentIndex(i);
}
void OptionsDialog::SetScreenSize(int width, int height) {
	width_->setValue(width);
	height_->setValue(height);
}
int OptionsDialog::ScreenWidth() const { return width_->value(); }
int OptionsDialog::ScreenHeight() const { return height_->value(); }
int OptionsDialog::WheelAction(int which) const { return wheel_[which]->currentData().toInt(); }
void OptionsDialog::SetDefaultZoomIndex(int index) { zoom_->setCurrentIndex(std::clamp(index, 0, zoom_->count() - 1)); }
int OptionsDialog::DefaultZoomIndex() const { return zoom_->currentIndex(); }
void OptionsDialog::SetFitWidest(bool on) { fit_->setChecked(on); }
bool OptionsDialog::FitWidest() const { return fit_->isChecked(); }
void OptionsDialog::SetShowPagesInSlider(bool on) { slider_pages_->setChecked(on); }
bool OptionsDialog::ShowPagesInSlider() const { return slider_pages_->isChecked(); }
void OptionsDialog::SetVisualToolsAutohide(bool on) { autohide_->setChecked(on); }
bool OptionsDialog::VisualToolsAutohide() const { return autohide_->isChecked(); }
void OptionsDialog::SetScreenshotPath(QString const &path) {
	const int i = screenshot_->findText(path);
	screenshot_->setCurrentIndex(i >= 0 ? i : 0);
	// A folder set by hand is not one of the three tokens: it is kept unless the person picks another one.
	screenshot_custom_ = i >= 0 ? QString() : path;
	screenshot_touched_ = false;
}
QString OptionsDialog::ScreenshotPath() const {
	if (!screenshot_touched_ && !screenshot_custom_.isEmpty()) return screenshot_custom_;
	return screenshot_->currentText();
}
bool OptionsDialog::SoftLineBreak() const { return soft_->isChecked(); }

void OptionsDialog::SetHideChar(QString const &symbol) { hide_char_->setText(symbol); }
QString OptionsDialog::HideChar() const { return hide_char_->text(); }

void OptionsDialog::SetAutosaveSeconds(int seconds) { autosave_->setValue(seconds); }
int OptionsDialog::AutosaveSeconds() const { return autosave_->value(); }

}
