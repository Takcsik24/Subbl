#include "options_dialog.h"

#include "icons.h"

#include "colours.h"
#include "color_picker_dialog.h"
#include "i18n.h"
#include "paths.h"
#include "theme.h"

#include <algorithm>

#include <QCheckBox>
#include <QPushButton>
#include <QComboBox>
#include <QUrl>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFontDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QListWidget>
#include <QGuiApplication>
#include <QScreen>
#include <QScrollArea>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace suble_qt {

namespace {
/// A path box with a Browse button beside it, like Aegisub's OptionBrowse.
QWidget *PathRow(QLineEdit *edit, QPushButton *browse) {
	auto *row = new QWidget;
	auto *layout = new QHBoxLayout(row);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addWidget(edit, 1);
	layout->addWidget(browse);
	return row;
}
}

OptionsDialog::OptionsDialog(int scroll_step, bool soft_line_break, QWidget *parent) : QDialog(parent) {
	setWindowTitle(T("Options"));
	setWindowIcon(Icon("options_button"));   // as Aegisub's preferences.cpp: SetIcons(GETICONS(options_button))
	setObjectName("optionsDialog");

	auto *pages = new QListWidget;
	pages->setObjectName("optionsPages");
	pages->setMaximumWidth(160);
	auto *stack = new QStackedWidget;
	// Aegisub's page order, without the audio pages: General, Video (Screen here), Interface, Backup.
	auto add_page = [&](const char *title, QWidget *page) {
		pages->addItem(T(title));
		stack->addWidget(page);
	};
	add_page("General", BuildGeneralPage());
	add_page("Screen", BuildScreenPage(scroll_step));
	add_page("Interface", BuildInterfacePage(soft_line_break));
	add_page("Colors", BuildColoursPage());
	add_page("Backup", BuildBackupPage());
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

	// Open wide and tall enough for the longest page, the Colors one, to be read without scrolling,
	// but never larger than the screen.
	QSize wanted = layout->totalSizeHint();
	if (colours_page_) wanted = wanted.expandedTo(QSize(colours_page_->sizeHint().width() + pages->width() + 80,
	                                                    colours_page_->sizeHint().height() + 90));
	QSize room(1200, 900);
	if (QScreen *screen = QGuiApplication::primaryScreen())
		room = screen->availableGeometry().size() - QSize(80, 80);
	resize(wanted.boundedTo(room));
}

QWidget *OptionsDialog::BuildGeneralPage() {
	auto *page = new QWidget;
	auto *layout = new QVBoxLayout(page);
	auto *general = new QGroupBox(T("General"));
	auto *form = new QFormLayout(general);
	layout->addWidget(general);

	// Aegisub option "App/Show Toolbar".
	toolbar_show_ = new QCheckBox(T("Show main toolbar"));
	toolbar_show_->setObjectName("showToolbar");
	toolbar_show_->setChecked(kDefaultShowToolbar);
	form->addRow(toolbar_show_);

	// Aegisub option "App/Toolbar Icon Size", which it also puts here, under the toolbar's own switch.
	// The pictures are packed at 16, 20, 24, 32, 48 and 64, and a size between them is drawn from the
	// nearest of those, so any size in the range has a picture to show.
	toolbar_icon_size_ = new QSpinBox;
	toolbar_icon_size_->setObjectName("toolbarIconSize");
	toolbar_icon_size_->setRange(8, 64);
	toolbar_icon_size_->setValue(kDefaultToolbarIconSize);
	form->addRow(T("Toolbar Icon Size"), toolbar_icon_size_);

	// Suble's own, asked for by the owner and sitting under the toolbar's: the edit box's buttons
	// wear their pictures at this size. Aegisub draws those at 16 and offers no say over it.
	edit_bar_icon_size_ = new QSpinBox;
	edit_bar_icon_size_->setObjectName("editBarIconSize");
	edit_bar_icon_size_->setRange(8, 64);
	edit_bar_icon_size_->setValue(kDefaultEditBarIconSize);
	form->addRow(T("Edit Bar Icon Size"), edit_bar_icon_size_);

	// Aegisub option "App/Auto/Load Linked Files". Aegisub asks by default; Suble loads, because the
	// linked files are the pages themselves, not something beside the subtitles.
	load_linked_ = new QComboBox;
	load_linked_->setObjectName("loadLinkedFiles");
	for (const char *name : {"Never", "Always", "Ask"}) load_linked_->addItem(T(name));
	load_linked_->setCurrentIndex(kDefaultLoadLinked);
	load_linked_->setToolTip(T("Whether the linked page images of a project are read when it is opened"));
	form->addRow(T("Automatically load linked files"), load_linked_);

	// Aegisub option "Limits/Undo Levels".
	undo_levels_ = new QSpinBox;
	undo_levels_->setObjectName("undoLevels");
	undo_levels_->setRange(2, 10000);
	undo_levels_->setValue(kDefaultUndoLevels);
	form->addRow(T("Undo Levels"), undo_levels_);

	// Suble's own (requirements section 10): Fit text shrinks a line no further than this.
	fit_min_size_ = new QSpinBox;
	fit_min_size_->setObjectName("fitMinSize");
	fit_min_size_->setRange(1, 1000);
	fit_min_size_->setValue(kDefaultFitMinSize);
	fit_min_size_->setToolTip(T("Fit text never shrinks a line below this font size; a line that would "
	                            "need less is left as it is and reported instead."));
	form->addRow(T("Minimum font size for fit text"), fit_min_size_);

	auto *recent = new QGroupBox(T("Recently Used Lists"));
	auto *recent_form = new QFormLayout(recent);
	layout->addWidget(recent);
	// Aegisub option "Limits/MRU".
	mru_files_ = new QSpinBox;
	mru_files_->setObjectName("mruFiles");
	mru_files_->setRange(0, 16);
	mru_files_->setValue(kDefaultMruFiles);
	recent_form->addRow(T("Files"), mru_files_);

	// Not here, and why (requirements section 13): "Check for updates on startup" (Suble has no updater),
	// "Save UI state in subtitles files" (Suble saves .suble projects, which carry the editor's state in
	// the project itself, and its only ASS output is Export, which copies the script without the
	// [Aegisub Project Garbage] section, exactly as Aegisub's own exporter does), "Toolbar Icon Size"
	// (no toolbar icons yet) and the Find/Replace limit (no Find/Replace yet).
	layout->addStretch(1);
	return page;
}

QWidget *OptionsDialog::BuildInterfacePage(bool soft_line_break) {
	// Aegisub's Interface page, in its groups. The screen scroll speed is Suble's own and sits with the
	// other screen options, on the Screen page.
	auto *page = new QWidget;
	auto *layout = new QVBoxLayout(page);

	// Suble's own: the look of the window itself. Aegisub follows the system and has no such option.
	auto *look_group = new QGroupBox(T("Appearance"));
	auto *look_form = new QFormLayout(look_group);
	layout->addWidget(look_group);
	theme_ = new QComboBox;
	theme_->setObjectName("themeMode");
	theme_->addItem(theme::NameOf(theme::Mode::Dark));
	theme_->addItem(theme::NameOf(theme::Mode::Light));
	theme_->setToolTip(T("The colours of the window itself. The grid and the edit box have their own, on the Colors page."));
	look_form->addRow(T("Mode"), theme_);

	auto *edit_group = new QGroupBox(T("Edit Box"));
	auto *form = new QFormLayout(edit_group);
	layout->addWidget(edit_group);

	// Aegisub option "App/Call Tips": the tag under the caret shows its arguments while typing.
	calltips_ = new QCheckBox(T("Enable call tips"));
	calltips_->setObjectName("callTips");
	calltips_->setChecked(kDefaultCallTips);
	form->addRow(calltips_);

	// Aegisub option "Subtitle/Edit Box/Soft Line Break".
	soft_ = new QCheckBox(T("Shift+Enter adds \\n"));
	soft_->setObjectName("softLineBreak");
	soft_->setChecked(soft_line_break);
	form->addRow(soft_);

	// Aegisub option "Subtitle/Highlight/Syntax".
	syntax_ = new QCheckBox(T("Enable syntax highlighting"));
	syntax_->setObjectName("syntaxHighlighting");
	syntax_->setChecked(kDefaultSyntaxHighlighting);
	form->addRow(syntax_);

	// Aegisub option "Path/Dictionary", which its Interface page shows beside the edit box options.
	// Downloaded dictionaries and the person's own word list live here; the ones that ship with Suble
	// stay in ?data/dictionaries and are read as well.
	dictionary_path_ = new QLineEdit(QString::fromLatin1(kDefaultDictionaryPath));
	dictionary_path_->setObjectName("dictionaryPath");
	dictionary_browse_ = new QPushButton(T("Browse..."));
	dictionary_browse_->setObjectName("dictionaryPathBrowse");
	connect(dictionary_browse_, &QPushButton::clicked, this, [this] { BrowseInto(dictionary_path_); });
	form->addRow(T("Dictionaries path"), PathRow(dictionary_path_, dictionary_browse_));

	// Aegisub's OptionFont: the face and the size of the text in the box.
	edit_font_ = new QLineEdit;
	edit_font_->setObjectName("editBoxFont");
	edit_font_->setReadOnly(true);
	edit_font_choose_ = new QPushButton(T("Choose..."));
	edit_font_choose_->setObjectName("editBoxFontChoose");
	connect(edit_font_choose_, &QPushButton::clicked, this, [this] { ChooseFont(edit_font_); });
	form->addRow(T("Font"), PathRow(edit_font_, edit_font_choose_));

	auto *grid_group = new QGroupBox(T("Grid"));
	auto *grid_form = new QFormLayout(grid_group);
	layout->addWidget(grid_group);

	// Aegisub option "Subtitle/Grid/Focus Allow".
	grid_focus_ = new QCheckBox(T("Focus grid on click"));
	grid_focus_->setObjectName("focusGridOnClick");
	grid_focus_->setChecked(kDefaultFocusGridOnClick);
	grid_focus_->setToolTip(T("Off: clicking a line in the grid leaves the typing where it is"));
	grid_form->addRow(grid_focus_);

	// Aegisub option "Subtitle/Grid/Hide Overrides Char".
	hide_char_ = new QLineEdit;
	hide_char_->setObjectName("hideOverridesChar");
	hide_char_->setMaxLength(8);
	hide_char_->setToolTip(T("What Simplify Tags shows in place of a block of override tags"));
	grid_form->addRow(T("Hide overrides symbol"), hide_char_);

	grid_font_ = new QLineEdit;
	grid_font_->setObjectName("gridFont");
	grid_font_->setReadOnly(true);
	grid_font_choose_ = new QPushButton(T("Choose..."));
	grid_font_choose_->setObjectName("gridFontChoose");
	connect(grid_font_choose_, &QPushButton::clicked, this, [this] { ChooseFont(grid_font_); });
	grid_form->addRow(T("Font"), PathRow(grid_font_, grid_font_choose_));

	auto *assistant_group = new QGroupBox(T("Translation Assistant"));
	auto *assistant_form = new QFormLayout(assistant_group);
	layout->addWidget(assistant_group);
	// Aegisub option "Tool/Translation Assistant/Skip Whitespace".
	skip_whitespace_ = new QCheckBox(T("Skip over whitespace"));
	skip_whitespace_->setObjectName("skipWhitespace");
	skip_whitespace_->setChecked(kDefaultSkipWhitespace);
	assistant_form->addRow(skip_whitespace_);

	// Aegisub's Character Counter group is not here: Suble has no character counter yet, and its two
	// thresholds count characters per second, which pages have none of (requirements section 13).
	layout->addStretch(1);

	return page;
}

QWidget *OptionsDialog::BuildScreenPage(int scroll_step) {
	// Aegisub's Video page, in its order and with its group boxes.
	auto *page = new QWidget;
	auto *screen_layout = new QVBoxLayout(page);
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

	// Suble's own: how far one notch of the wheel scrolls.
	scroll_ = new QSpinBox;
	scroll_->setObjectName("scrollSpeed");
	scroll_->setRange(20, 2000);
	scroll_->setSingleStep(20);
	scroll_->setSuffix(" px");
	scroll_->setValue(scroll_step);
	scroll_->setToolTip(T("How far the screen scrolls for one step of the mouse wheel"));
	screen_form->addRow(T("Screen scroll speed (per mouse wheel step)"), scroll_);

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
	return page;
}

QWidget *OptionsDialog::BuildColoursPage() {
	// Aegisub's Interface > Colors page, without the audio groups: Suble has no audio display.
	auto *page = new QWidget;
	auto *layout = new QVBoxLayout(page);
	// The themes beside "Factory" are sgt0's, shipped as data files under their own GPL-3 licence, so
	// the page says where they come from and links to him.
	auto *credit = new QHBoxLayout;
	auto *thanks = new QLabel(T("Aegisub themes by sgt0, thanks to him!"));
	thanks->setObjectName("themeCredit");
	credit->addWidget(thanks);
	theme_credit_ = new QPushButton(T("Visit the creator's site"));
	theme_credit_->setObjectName("themeCreditLink");
	theme_credit_->setAutoDefault(false);
	theme_credit_->setToolTip(QLatin1String(kThemesUrl));
	connect(theme_credit_, &QPushButton::clicked, this,
	        [] { QDesktopServices::openUrl(QUrl(QLatin1String(kThemesUrl))); });
	credit->addWidget(theme_credit_);
	credit->addStretch(1);
	layout->addLayout(credit);

	// Suble's own: the whole set at once. "Factory" is Aegisub's; the others are theme files beside the
	// program (themes/README.md says where they come from).
	auto *theme_row = new QFormLayout;
	colour_theme_ = new QComboBox;
	colour_theme_->setObjectName("colourTheme");
	colour_theme_->addItems(colours::Themes());
	colour_theme_->setCurrentText(colours::CurrentTheme());
	connect(colour_theme_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
	        [this](int) { ShowTheme(); });
	theme_row->addRow(T("Color Theme"), colour_theme_);
	layout->addLayout(theme_row);

	auto *syntax_group = new QGroupBox(T("Syntax Highlighting"));
	auto *syntax_form = new QFormLayout(syntax_group);
	auto *grid_group = new QGroupBox(T("Subtitle Grid"));
	auto *grid_form = new QFormLayout(grid_group);
	auto *tools_group = new QGroupBox(T("Visual Typesetting Tools"));
	auto *tools_form = new QFormLayout(tools_group);
	layout->addWidget(syntax_group);
	layout->addWidget(grid_group);
	layout->addWidget(tools_group);

	// Aegisub's own labels, in its order.
	struct Row { const char *name, *label; };
	static const Row kSyntax[] = {
		{"Subtitle/Background", "Background"},
		{"Subtitle/Syntax/Normal", "Normal"},
		{"Subtitle/Syntax/Comment", "Comments"},
		{"Subtitle/Syntax/Drawing Command", "Drawing Commands"},
		{"Subtitle/Syntax/Drawing X", "Drawing X Coords"},
		{"Subtitle/Syntax/Drawing Y", "Drawing Y Coords"},
		{"Subtitle/Syntax/Brackets", "Brackets"},
		{"Subtitle/Syntax/Slashes", "Slashes and Parentheses"},
		{"Subtitle/Syntax/Tags", "Tags"},
		{"Subtitle/Syntax/Parameters", "Parameters"},
		{"Subtitle/Syntax/Error", "Error"},
		{"Subtitle/Syntax/Background/Error", "Error Background"},
		{"Subtitle/Syntax/Line Break", "Line Break"},
	};
	static const Row kGrid[] = {
		{"Subtitle Grid/Standard", "Standard foreground"},
		{"Subtitle Grid/Background/Background", "Standard background"},
		{"Subtitle Grid/Selection", "Selection foreground"},
		{"Subtitle Grid/Background/Selection", "Selection background"},
		{"Subtitle Grid/Background/Inframe", "Current page background"},
		{"Subtitle Grid/Background/Comment", "Comment background"},
		{"Subtitle Grid/Background/Selected Comment", "Selected comment background"},
		{"Subtitle Grid/Header", "Header background"},
		{"Subtitle Grid/Left Column", "Left Column"},
		{"Subtitle Grid/Active Border", "Active Line Border"},
		{"Subtitle Grid/Lines", "Lines"},
	};
	// Aegisub's own Visual Typesetting Tools group, in its order
	static const Row kTools[] = {
		{"Visual Tools/Lines Primary", "Primary Lines"},
		{"Visual Tools/Lines Secondary", "Secondary Lines"},
		{"Visual Tools/Highlight Primary", "Primary Highlight"},
		{"Visual Tools/Highlight Secondary", "Secondary Highlight"},
	};
	auto add_rows = [this](QFormLayout *form, Row const *rows, size_t count) {
		for (size_t i = 0; i < count; ++i) {
			const QString name = QLatin1String(rows[i].name);
			auto *button = new QPushButton;
			button->setObjectName("colour:" + name);
			button->setAutoDefault(false);
			button->setMinimumWidth(80);
			colour_buttons_.insert(name, button);
			SetColour(name, colours::Get(name));
			connect(button, &QPushButton::clicked, this, [this, name] { PickColour(name); });
			form->addRow(T(rows[i].label), button);
		}
	};
	add_rows(syntax_form, kSyntax, sizeof(kSyntax) / sizeof(kSyntax[0]));
	add_rows(grid_form, kGrid, sizeof(kGrid) / sizeof(kGrid[0]));
	add_rows(tools_form, kTools, sizeof(kTools) / sizeof(kTools[0]));

	// Aegisub keeps the alpha in a group of its own, so the colour buttons above are not stretched
	auto *alpha_group = new QGroupBox(T("Visual Typesetting Tools Alpha"));
	auto *alpha_form = new QFormLayout(alpha_group);
	shaded_alpha_ = new QDoubleSpinBox;
	shaded_alpha_->setObjectName("shadedAreaAlpha");
	shaded_alpha_->setRange(0, 1);
	shaded_alpha_->setSingleStep(0.1);
	shaded_alpha_->setDecimals(2);
	shaded_alpha_->setValue(colours::ShadedAreaAlpha());
	shaded_alpha_->setToolTip(T("How solid the shade over the clipped-out part of a page is"));
	alpha_form->addRow(T("Shaded Area"), shaded_alpha_);
	layout->addWidget(alpha_group);

	// Aegisub's Highlight visible subtitles belongs to the grid's look, so it sits with these.
	highlight_page_ = new QCheckBox(T("Highlight the lines of the page on the screen"));
	highlight_page_->setObjectName("highlightCurrentPage");
	highlight_page_->setChecked(true);
	grid_form->addRow(highlight_page_);

	auto *reset = new QPushButton(T("Reset to the theme's colors"));
	reset->setObjectName("resetColours");
	reset->setAutoDefault(false);
	connect(reset, &QPushButton::clicked, this, [this] { ShowTheme(); });
	layout->addWidget(reset);
	layout->addStretch(1);

	colours_page_ = page;
	auto *scroll = new QScrollArea;
	scroll->setWidgetResizable(true);
	scroll->setWidget(page);
	// a scroll area paints its viewport in the lighter Base colour, which left this page paler than the
	// others; it takes the dialog's own background instead
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setBackgroundRole(QPalette::Window);
	scroll->viewport()->setBackgroundRole(QPalette::Window);
	page->setBackgroundRole(QPalette::Window);
	return scroll;
}

void OptionsDialog::ShowTheme() {
	for (auto it = colour_buttons_.begin(); it != colour_buttons_.end(); ++it)
		SetColour(it.key(), colours::ThemeColour(it.key(), ColourTheme()));
}

QString OptionsDialog::ColourTheme() const { return colour_theme_->currentText(); }

void OptionsDialog::SetColourTheme(QString const &theme) {
	const int i = colour_theme_->findText(theme);
	if (i >= 0) colour_theme_->setCurrentIndex(i);
}

void OptionsDialog::PickColour(QString const &name) {
	const QColor now = Colour(name);
	ColorPickerDialog picker(agi::Color(now.red(), now.green(), now.blue()), false, this);
	picker.setWindowTitle(T("Select Color"));
	picker.on_finished = [this, name](bool ok, agi::Color colour) {
		if (ok) SetColour(name, QColor(colour.r, colour.g, colour.b));
	};
	picker.exec();
}

void OptionsDialog::SetColour(QString const &name, QColor const &colour) {
	QPushButton *button = colour_buttons_.value(name);
	if (!button || !colour.isValid()) return;
	colour_values_[name] = colour;
	// the button is the swatch, as Aegisub's colour buttons are
	button->setStyleSheet(QString("background-color: %1; border: 1px solid palette(mid);")
	                      .arg(colour.name(QColor::HexRgb)));
	button->setText(colour.name(QColor::HexRgb));
}

QColor OptionsDialog::Colour(QString const &name) const {
	return colour_values_.value(name, colours::Get(name));
}

QStringList OptionsDialog::ColourNames() const { return colour_values_.keys(); }

void OptionsDialog::SetHighlightCurrentPage(bool on) { highlight_page_->setChecked(on); }
bool OptionsDialog::HighlightCurrentPage() const { return highlight_page_->isChecked(); }

QWidget *OptionsDialog::BuildBackupPage() {
	// Aegisub's Backup page: Automatic Save and Automatic Backup.
	auto *page = new QWidget;
	auto *layout = new QVBoxLayout(page);

	auto *save_group = new QGroupBox(T("Automatic Save"));
	auto *save_form = new QFormLayout(save_group);
	layout->addWidget(save_group);

	// Aegisub option "App/Auto/Save".
	autosave_enable_ = new QCheckBox(T("Enable"));
	autosave_enable_->setObjectName("autosaveEnable");
	autosave_enable_->setChecked(kDefaultAutosaveOn);
	save_form->addRow(autosave_enable_);

	// Aegisub option "App/Auto/Save Every Seconds".
	autosave_ = new QSpinBox;
	autosave_->setObjectName("autosaveSeconds");
	autosave_->setRange(1, 3600);
	autosave_->setSuffix(" s");
	autosave_->setValue(kDefaultAutosaveSeconds);
	save_form->addRow(T("Interval in seconds"), autosave_);

	// Aegisub option "Path/Auto/Save".
	autosave_path_ = new QLineEdit(QString::fromLatin1(kDefaultAutosavePath));
	autosave_path_->setObjectName("autosavePath");
	autosave_browse_ = new QPushButton(T("Browse..."));
	autosave_browse_->setObjectName("autosavePathBrowse");
	save_form->addRow(T("Path"), PathRow(autosave_path_, autosave_browse_));

	// Aegisub option "App/Auto/Save on Every Change": it saves the project itself after every change,
	// not a copy (subs_controller.cpp), so it does not follow the Enable box above.
	autosave_change_ = new QCheckBox(T("Autosave after every change"));
	autosave_change_->setObjectName("autosaveEveryChange");
	autosave_change_->setChecked(kDefaultAutosaveEveryChange);
	autosave_change_->setToolTip(T("Saves the project itself after every change, once it has a file name"));
	save_form->addRow(autosave_change_);

	auto *backup_group = new QGroupBox(T("Automatic Backup"));
	auto *backup_form = new QFormLayout(backup_group);
	layout->addWidget(backup_group);

	// Aegisub option "App/Auto/Backup": the project as it was before this session, copied once on open.
	backup_enable_ = new QCheckBox(T("Enable"));
	backup_enable_->setObjectName("backupEnable");
	backup_enable_->setChecked(kDefaultBackupOn);
	backup_form->addRow(backup_enable_);

	// Aegisub option "Path/Auto/Backup".
	backup_path_ = new QLineEdit(QString::fromLatin1(kDefaultBackupPath));
	backup_path_->setObjectName("backupPath");
	backup_browse_ = new QPushButton(T("Browse..."));
	backup_browse_->setObjectName("backupPathBrowse");
	backup_form->addRow(T("Path"), PathRow(backup_path_, backup_browse_));

	// The interval and the paths follow their Enable box, as in Aegisub.
	auto follow = [this](QCheckBox *box, QList<QWidget *> const &widgets) {
		auto apply = [box, widgets] { for (QWidget *w : widgets) w->setEnabled(box->isChecked()); };
		connect(box, &QCheckBox::toggled, this, apply);
		apply();
	};
	// Aegisub links the interval and the path to the Enable box, but not "after every change".
	follow(autosave_enable_, {autosave_, autosave_path_, autosave_browse_});
	follow(backup_enable_, {backup_path_, backup_browse_});

	connect(autosave_browse_, &QPushButton::clicked, this, [this] { BrowseInto(autosave_path_); });
	connect(backup_browse_, &QPushButton::clicked, this, [this] { BrowseInto(backup_path_); });

	layout->addStretch(1);
	return page;
}

void OptionsDialog::ChooseFont(QLineEdit *edit) {
	bool chosen = false;
	const QFont font = QFontDialog::getFont(&chosen, FontOf(edit), this, T("Choose a font"));
	if (chosen) ShowFont(edit, font);
}

void OptionsDialog::ShowFont(QLineEdit *edit, QFont const &font) {
	edit->setText(QString("%1, %2").arg(font.family()).arg(font.pointSize()));
}

QFont OptionsDialog::FontOf(QLineEdit const *edit) {
	const QStringList parts = edit->text().split(',');
	QFont font;
	if (!parts.isEmpty() && !parts.first().trimmed().isEmpty()) font.setFamily(parts.first().trimmed());
	if (parts.size() > 1) {
		const int size = parts.at(1).trimmed().toInt();
		if (size > 0) font.setPointSize(size);
	}
	return font;
}

void OptionsDialog::BrowseInto(QLineEdit *edit) {
	const QString start = paths::DecodeString(edit->text());
	const QString chosen = QFileDialog::getExistingDirectory(this, T("Choose a folder"), start);
	if (!chosen.isEmpty()) edit->setText(chosen);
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

void OptionsDialog::SetThemeMode(theme::Mode mode) {
	theme_->setCurrentIndex(mode == theme::Mode::Light ? 1 : 0);
}
theme::Mode OptionsDialog::ThemeMode() const {
	return theme_->currentIndex() == 1 ? theme::Mode::Light : theme::Mode::Dark;
}
void OptionsDialog::SetCallTips(bool on) { calltips_->setChecked(on); }
bool OptionsDialog::CallTips() const { return calltips_->isChecked(); }
void OptionsDialog::SetSyntaxHighlighting(bool on) { syntax_->setChecked(on); }
bool OptionsDialog::SyntaxHighlighting() const { return syntax_->isChecked(); }
void OptionsDialog::SetFocusGridOnClick(bool on) { grid_focus_->setChecked(on); }
bool OptionsDialog::FocusGridOnClick() const { return grid_focus_->isChecked(); }
void OptionsDialog::SetSkipWhitespace(bool on) { skip_whitespace_->setChecked(on); }
bool OptionsDialog::SkipWhitespace() const { return skip_whitespace_->isChecked(); }
void OptionsDialog::SetEditBoxFont(QFont const &font) { ShowFont(edit_font_, font); }
QFont OptionsDialog::EditBoxFont() const { return FontOf(edit_font_); }
void OptionsDialog::SetGridFont(QFont const &font) { ShowFont(grid_font_, font); }
QFont OptionsDialog::GridFont() const { return FontOf(grid_font_); }

void OptionsDialog::SetDictionaryPath(QString const &path) { dictionary_path_->setText(path); }
QString OptionsDialog::DictionaryPath() const { return dictionary_path_->text().trimmed(); }

void OptionsDialog::SetHideChar(QString const &symbol) { hide_char_->setText(symbol); }
QString OptionsDialog::HideChar() const { return hide_char_->text(); }

void OptionsDialog::SetAutosaveSeconds(int seconds) {
	// 0 turns the automatic copies off, as the one setting on the old Interface page did.
	autosave_enable_->setChecked(seconds > 0);
	if (seconds > 0) autosave_->setValue(std::clamp(seconds, autosave_->minimum(), autosave_->maximum()));
}
int OptionsDialog::AutosaveSeconds() const { return autosave_enable_->isChecked() ? autosave_->value() : 0; }
void OptionsDialog::SetAutosavePath(QString const &path) { autosave_path_->setText(path); }
QString OptionsDialog::AutosavePath() const { return autosave_path_->text().trimmed(); }
void OptionsDialog::SetAutosaveEveryChange(bool on) { autosave_change_->setChecked(on); }
bool OptionsDialog::AutosaveEveryChange() const { return autosave_change_->isChecked(); }
void OptionsDialog::SetBackupOnOpen(bool on) { backup_enable_->setChecked(on); }
bool OptionsDialog::BackupOnOpen() const { return backup_enable_->isChecked(); }
void OptionsDialog::SetBackupPath(QString const &path) { backup_path_->setText(path); }
QString OptionsDialog::BackupPath() const { return backup_path_->text().trimmed(); }

void OptionsDialog::SetShowToolbar(bool on) { toolbar_show_->setChecked(on); }
bool OptionsDialog::ShowToolbar() const { return toolbar_show_->isChecked(); }
void OptionsDialog::SetLoadLinkedFiles(int mode) {
	if (mode >= 0 && mode < load_linked_->count()) load_linked_->setCurrentIndex(mode);
}
int OptionsDialog::LoadLinkedFiles() const { return load_linked_->currentIndex(); }
void OptionsDialog::SetToolbarIconSize(int size) { toolbar_icon_size_->setValue(size); }

void OptionsDialog::SetEditBarIconSize(int size) { edit_bar_icon_size_->setValue(size); }

void OptionsDialog::SetUndoLevels(int levels) { undo_levels_->setValue(levels); }
void OptionsDialog::SetShadedAreaAlpha(double alpha) { shaded_alpha_->setValue(alpha); }
double OptionsDialog::ShadedAreaAlpha() const { return shaded_alpha_->value(); }
void OptionsDialog::SetFitMinSize(int size) { fit_min_size_->setValue(size); }
int OptionsDialog::FitMinSize() const { return fit_min_size_->value(); }
int OptionsDialog::ToolbarIconSize() const { return toolbar_icon_size_->value(); }

int OptionsDialog::EditBarIconSize() const { return edit_bar_icon_size_->value(); }

int OptionsDialog::UndoLevels() const { return undo_levels_->value(); }
void OptionsDialog::SetMruFiles(int count) { mru_files_->setValue(count); }
int OptionsDialog::MruFiles() const { return mru_files_->value(); }

}
