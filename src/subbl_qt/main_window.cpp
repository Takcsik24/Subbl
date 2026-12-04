#include "main_window.h"

#include "i18n.h"

#include <QAction>
#include <QApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSlider>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QToolBar>
#include <QVBoxLayout>

namespace subbl_qt {

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
	setWindowTitle(T("Untitled - Subbl"));
	resize(1280, 800);
	BuildMenus();
	BuildToolBar();
	BuildCentral();
	statusBar()->showMessage(T("Ready"));
}

QAction *MainWindow::actionByName(const QString &name) const {
	return actions_.value(name, nullptr);
}

QMenu *MainWindow::AddMenu(const QString &title) {
	return menuBar()->addMenu(title);
}

QAction *MainWindow::AddAction(QMenu *menu, const QString &name, const QString &text,
                               const QKeySequence &shortcut, bool enabled) {
	auto *action = new QAction(text, this);
	action->setObjectName(name);
	if (!shortcut.isEmpty()) action->setShortcut(shortcut);
	action->setEnabled(enabled);
	if (menu) menu->addAction(action);
	actions_.insert(name, action);
	return action;
}

void MainWindow::BuildMenus() {
	using QKS = QKeySequence;

	auto *file = AddMenu(T("&File"));
	AddAction(file, "subtitle/new", T("&New Subtitles"), QKS::New);
	AddAction(file, "subtitle/open", T("&Open Subtitles..."), QKS::Open);
	AddAction(file, "subtitle/open/charset", T("O&pen Subtitles with Charset..."));
	AddAction(file, "subtitle/open/autosave", T("Open &Autosaved Subtitles..."));
	AddAction(file, "subtitle/save", T("&Save Subtitles"), QKS::Save);
	AddAction(file, "subtitle/save/as", T("Save Subtitles &as..."), QKS(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
	AddAction(file, "tool/export", T("&Export Subtitles..."));
	auto *recent = file->addMenu(T("Recent"));
	recent->setObjectName("recent/subtitle");
	recent->setEnabled(false);
	file->addSeparator();
	AddAction(file, "subtitle/properties", T("Script P&roperties..."));
	AddAction(file, "subtitle/attachment", T("A&ttachments..."));
	AddAction(file, "tool/font_collector", T("&Fonts Collector..."));
	file->addSeparator();
	AddAction(file, "app/new_window", T("New &Window"));
	auto *exit = AddAction(file, "app/exit", T("E&xit"), QKS(Qt::CTRL | Qt::Key_Q), true);
	connect(exit, &QAction::triggered, this, &QWidget::close);

	auto *edit = AddMenu(T("&Edit"));
	AddAction(edit, "edit/undo", T("&Undo"), QKS::Undo);
	AddAction(edit, "edit/redo", T("&Redo"), QKS::Redo);
	edit->addSeparator();
	AddAction(edit, "edit/line/cut", T("Cu&t Lines"));
	AddAction(edit, "edit/line/copy", T("&Copy Lines"));
	AddAction(edit, "edit/line/paste", T("&Paste Lines"));
	AddAction(edit, "edit/line/paste/over", T("Paste Lines &Over..."));
	edit->addSeparator();
	AddAction(edit, "subtitle/select/all", T("Select &All Lines"), QKS::SelectAll);

	auto *sub = AddMenu(T("&Subtitle"));
	AddAction(sub, "tool/style/manager", T("&Styles Manager..."));
	AddAction(sub, "tool/style/assistant", T("St&yling Assistant..."));
	AddAction(sub, "tool/translation_assistant", T("&Translation Assistant..."));
	AddAction(sub, "subtitle/spellcheck", T("Spe&ll Checker..."));
	sub->addSeparator();
	auto *insert = sub->addMenu(T("&Insert Lines"));
	AddAction(insert, "subtitle/insert/before", T("&Before Current"));
	AddAction(insert, "subtitle/insert/after", T("&After Current"));
	AddAction(sub, "edit/line/duplicate", T("&Duplicate Lines"));
	AddAction(sub, "edit/line/delete", T("&Delete Lines"));
	sub->addSeparator();
	auto *join = sub->addMenu(T("&Join Lines"));
	AddAction(join, "edit/line/join/concatenate", T("&Concatenate"));
	sub->addSeparator();
	AddAction(sub, "grid/swap", T("S&wap Lines"));

	auto *screen = AddMenu(T("S&creen"));
	AddAction(screen, "screen/open", T("&Open Image(s)..."));
	AddAction(screen, "screen/close", T("&Close Image(s)"));
	auto *screen_recent = screen->addMenu(T("Recent"));
	screen_recent->setObjectName("recent/images");
	screen_recent->setEnabled(false);
	screen->addSeparator();
	AddAction(screen, "screen/detach", T("&Detach Screen"));
	auto *zoom = screen->addMenu(T("Set &Zoom"));
	AddAction(zoom, "screen/zoom/50", T("&50%"));
	AddAction(zoom, "screen/zoom/100", T("&100%"));
	AddAction(zoom, "screen/zoom/200", T("&200%"));
	AddAction(screen, "screen/reset_pan", T("&Reset Screen Pan"));

	auto *automation = AddMenu(T("A&utomation"));
	AddAction(automation, "am/manager", T("&Automation Manager..."));
	automation->addSeparator();

	auto *view = AddMenu(T("Vie&w"));
	AddAction(view, "app/language", T("&Language..."));
	AddAction(view, "app/options", T("&Options..."));
	view->addSeparator();
	AddAction(view, "grid/tags/show", T("Show &Tags"));
	AddAction(view, "grid/tags/simplify", T("&Simplify Tags"));
	AddAction(view, "grid/tags/hide", T("&Hide Tags"));
	view->addSeparator();
	AddAction(view, "app/toggle/toolbar", T("Show &Toolbar"), QKeySequence(), true);

	auto *help = AddMenu(T("&Help"));
	AddAction(help, "help/contents", T("&Contents"));
	help->addSeparator();
	AddAction(help, "help/website", T("&Website"));
	AddAction(help, "help/bugs", T("&Bug Tracker"));
	help->addSeparator();
	AddAction(help, "app/updates", T("Check for &Updates..."));
	AddAction(help, "app/about", T("&About"), QKeySequence(), true);
	AddAction(help, "app/log", T("&Log Window"));
}

void MainWindow::BuildToolBar() {
	toolbar_ = addToolBar(T("Main"));
	toolbar_->setObjectName("mainToolBar");
	toolbar_->setMovable(false);

	// Order from the requirements, section 6. Existing menu actions are reused.
	// Short labels keep every button visible until icons arrive; the tooltip has the full name.
	struct Entry { const char *name; const char *label; const char *full; };
	static const Entry entries[] = {
		{"subtitle/new", "New", nullptr},
		{"subtitle/open", "Open", nullptr},
		{"subtitle/save", "Save", nullptr},
		{"screen/zoom/in", "Zoom +", "Zoom image in"},
		{"screen/zoom/out", "Zoom -", "Zoom image out"},
		{"tool/style/manager", "Styles", nullptr},
		{"subtitle/properties", "Script", nullptr},
		{"tool/font_collector", "Fonts", nullptr},
		{"am/manager", "Automation", nullptr},
		{"tool/style/assistant", "Styling", nullptr},
		{"tool/translation_assistant", "Translate", nullptr},
		{"subtitle/spellcheck", "Spelling", nullptr},
		{"app/options", "Config", nullptr},
		{"grid/tags/cycle", "Tags", "Cycle through tag hiding modes"},
	};
	for (const auto &e : entries) {
		QAction *action = actionByName(e.name);
		if (!action) action = AddAction(nullptr, e.name, T(e.full));
		QString full = e.full ? T(e.full) : action->text();
		full.remove('&');
		if (full.endsWith("...")) full.chop(3);
		action->setIconText(T(e.label));
		action->setToolTip(full);
		toolbar_->addAction(action);
	}

	auto *toggle = actionByName("app/toggle/toolbar");
	toggle->setCheckable(true);
	toggle->setChecked(true);
	connect(toggle, &QAction::toggled, toolbar_, &QWidget::setVisible);
}

void MainWindow::BuildCentral() {
	pages_ = new QListWidget;
	pages_->setObjectName("pagesPanel");
	pages_->setMinimumWidth(120);

	visual_tools_ = new QToolBar(T("Visual tools"));
	visual_tools_->setObjectName("visualToolsBar");
	visual_tools_->setOrientation(Qt::Vertical);
	visual_tools_->setMovable(false);
	for (const char *name : {"visual/standard", "visual/move", "visual/resize"}) {
		auto *a = AddAction(nullptr, name, T(name));
		visual_tools_->addAction(a);
	}

	auto *screen_label = new QLabel(T("No images"));
	screen_label->setAlignment(Qt::AlignCenter);
	screen_ = new QScrollArea;
	screen_->setObjectName("screen");
	screen_->setWidget(screen_label);
	screen_->setWidgetResizable(true);
	screen_->setMinimumSize(200, 150);

	auto *screen_row = new QWidget;
	auto *row = new QHBoxLayout(screen_row);
	row->setContentsMargins(0, 0, 0, 0);
	row->setSpacing(0);
	row->addWidget(visual_tools_);
	row->addWidget(screen_, 1);

	seek_ = new QSlider(Qt::Horizontal);
	seek_->setObjectName("seekBar");
	seek_->setEnabled(false);

	edit_box_ = new QPlainTextEdit;
	edit_box_->setObjectName("editBox");
	edit_box_->setMaximumHeight(110);
	edit_box_->setPlaceholderText(T("Enter the text of the selected line"));

	grid_ = new QTableWidget(0, 3);
	grid_->setObjectName("grid");
	grid_->setHorizontalHeaderLabels({"#", T("Style"), T("Text")});
	grid_->horizontalHeader()->setStretchLastSection(true);
	grid_->setSelectionBehavior(QAbstractItemView::SelectRows);

	auto *screen_block = new QWidget;
	auto *col = new QVBoxLayout(screen_block);
	col->setContentsMargins(0, 0, 0, 0);
	col->setSpacing(0);
	col->addWidget(screen_row, 1);
	col->addWidget(seek_);

	right_split_ = new QSplitter(Qt::Vertical);
	right_split_->addWidget(screen_block);
	right_split_->addWidget(edit_box_);
	right_split_->addWidget(grid_);
	right_split_->setStretchFactor(0, 4);
	right_split_->setStretchFactor(1, 0);
	right_split_->setStretchFactor(2, 2);

	main_split_ = new QSplitter(Qt::Horizontal);
	main_split_->addWidget(pages_);
	main_split_->addWidget(right_split_);
	main_split_->setStretchFactor(0, 0);
	main_split_->setStretchFactor(1, 1);
	setCentralWidget(main_split_);
}

}
