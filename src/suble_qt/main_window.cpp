#include "main_window.h"

#include "ass_dialogue.h"
#include "ass_file.h"
#include "ass_style.h"
#include "color_picker_dialog.h"
#include "document_model.h"
#include "edit_bar.h"
#include "edit_box.h"
#include "about_dialog.h"
#include "attachments_dialog.h"
#include "autosave_dialog.h"
#include "export_dialog.h"
#include "fonts_collector_dialog.h"
#include "automation.h"
#include "automation_dialog.h"
#include "log_window.h"
#include "i18n.h"
#include "options_dialog.h"
#include "paste_over_dialog.h"
#include "search_dialog.h"
#include "select_lines_dialog.h"
#include "properties_dialog.h"
#include "style_editor_dialog.h"
#include "style_manager_dialog.h"
#include "styling_assistant_dialog.h"
#include "translation_assistant_dialog.h"
#include "paths.h"
#include "colours.h"
#include "grid_delegate.h"
#include "screen_widget.h"
#include "syntax_highlighter.h"
#include "theme.h"
#include "visual_tools.h"
#include "translations.h"
#ifdef SUBLE_HUNSPELL
#include "spellcheck_dialog.h"
#include "spellcheck_service.h"
#endif
#include "suble/charset.h"
#include "suble/document.h"
#include "suble_qt/free_to_grow.h"
#include "suble_qt/icons.h"

#include "suble/export.h"
#include "suble/bubble.h"
#include "suble/bubble_lines.h"
#include "suble/fit_text.h"
#include "suble/warnings.h"
#include "suble/line_ops.h"
#include "suble/shapes.h"
#include "suble/styles.h"
#include "suble/tag_edit.h"

#include <libaegisub/format.h>

#include <QAction>
#include <QClipboard>
#include <QEventLoop>
#include <QScopeGuard>
#include <QWindow>
#include <QGuiApplication>
#include <QLineEdit>
#include <QTextEdit>
#include <QApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QSlider>
#include <QStyleOptionSlider>
#include <QStyleFactory>
#include <QProxyStyle>
#include <QSplitter>
#include <QStatusBar>
#include <QActionGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSettings>
#include <QDateTime>
#include <QDir>
#include <QLineEdit>
#include <QScrollBar>

#include <set>
#include <QShortcut>
#include <QSignalBlocker>
#include <algorithm>
#include <memory>
#include <utility>
#include <QCollator>
#include <QComboBox>
#include <QSpinBox>
#include <QIcon>
#include <QPixmap>
#include <QPushButton>
#include <QAbstractButton>
#include <QDir>
#include <QFile>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QInputDialog>
#include <QFontDatabase>
#include <QFontDialog>
#include <QFileInfo>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QSaveFile>
#include <QTableView>
#include <QPainter>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QProcess>
#include <QTimer>
#include <QUrl>
#include <QWheelEvent>
#include <cmath>

namespace suble_qt {

namespace {
// Aegisub's grid wheel (base_grid.cpp): 3 rows per notch, a page minus 2 rows with Shift.
class GridView : public QTableView {
public:
	using QTableView::QTableView;
protected:
	void wheelEvent(QWheelEvent *event) override {
		progress_ += event->angleDelta().y();
		const int notches = progress_ / 120;
		progress_ %= 120;
		if (notches != 0) {
			const int row_height = std::max(1, verticalHeader()->defaultSectionSize());
			const int page = std::max(1, viewport()->height() / row_height - 2);
			const int step = (event->modifiers() & Qt::ShiftModifier) ? page : 3;
			verticalScrollBar()->setValue(verticalScrollBar()->value() - step * notches);
		}
		event->accept();
	}
private:
	int progress_ = 0;
};

// The zoom drop-down. Qt's own wheel handling steps from the selected item, but when the zoom is not on the
// 12.5% grid (for example a fitted 35.5%) no item is selected and the wheel would jump to the first one.
// Here the wheel steps from the real zoom to the next grid value, in the direction Aegisub turns the wheel
// into a zoom (video_display.cpp OnMouseWheel SCALE_VIDEO: the zoom follows the wheel, so up is larger),
// which is also the direction the wheel has over the screen itself.
class ZoomCombo : public QComboBox {
public:
	std::function<void(int)> on_step;   ///< -1 = previous (smaller) value, +1 = next (larger)
protected:
	void wheelEvent(QWheelEvent *event) override {
		progress_ += event->angleDelta().y();
		const int notches = progress_ / 120;
		progress_ %= 120;
		if (notches != 0 && on_step) on_step(notches > 0 ? 1 : -1);
		event->accept();
	}
private:
	int progress_ = 0;
};
}

static constexpr int kDefaultZoomIndex = OptionsDialog::kDefaultZoomIndex;

static QString ZoomText(double scale) {
	double percent = scale * 100.0;
	return (percent == double(int(percent)) ? QString::number(int(percent)) : QString::number(percent, 'f', 1)) + "%";
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
	setWindowTitle(T("Untitled - Suble"));
	resize(1280, 800);
	BuildMenus();
	BuildToolBar();
	BuildCentral();
	doc_.NewEmpty();
	model_ = new DocumentModel(doc_, this);
	grid_->setModel(model_);
	grid_->horizontalHeader()->setStretchLastSection(true);
	WireActions();
	// Before any image the zoom is the Default Zoom option (50%), not 100%.
	window_scale_ = DefaultZoom();
	pane_zoom_ = window_scale_;
	ShowZoom();
	doc_.Subscribe([this](suble::DocumentChange const &c) { OnDocumentChanged(c); });
	// Automation: the scripts every file shares and the ones this file names (Aegisub's
	// config::global_scripts and c->local_scripts), and the menu that lists their macros
	local_scripts_ = std::make_unique<automation::LocalScriptManager>(
	    doc_, [this] { return path_.isEmpty() ? opened_from_ : path_; }, this);
	local_scripts_->AddScriptChangeListener([this] { RegenerateAutomationMenu(); });
	global_scripts_listener_ = automation::GlobalScripts().AddScriptChangeListener([this] { RegenerateAutomationMenu(); });
	RegenerateAutomationMenu();
	UpdateUi();
	statusBar()->showMessage(T("Ready"));
}

MainWindow::~MainWindow() {
	automation::GlobalScripts().RemoveScriptChangeListener(global_scripts_listener_);
	delete automation_manager_;
}

// ---- Automation ----

std::unique_ptr<automation::DocumentHost> MainWindow::MakeAutomationHost() {
	automation::DocumentHost::Hooks hooks;
	hooks.filename = [this] { return path_.isEmpty() ? opened_from_ : path_; };
	QPointer<MainWindow> self(this);
	hooks.status = [self](QString const &text, int timeout) { if (self) self->statusBar()->showMessage(text, timeout); };
	hooks.window = this;
	return std::make_unique<automation::DocumentHost>(doc_, std::move(hooks));
}

automation::Macro *MainWindow::FindMacro(std::string const &name) const {
	for (automation::Macro *macro : automation::GlobalScripts().GetMacros())
		if (macro->Name() == name) return macro;
	for (automation::Macro *macro : local_scripts_->GetMacros())
		if (macro->Name() == name) return macro;
	return nullptr;
}

bool MainWindow::RunMacro(std::string const &name) {
	automation::Macro *macro = FindMacro(name);
	if (!macro) return false;
	auto host = MakeAutomationHost();
	if (!macro->Validate(*host)) return false;
	macro->Run(*host);
	FollowSelection();
	UpdateUi();
	return true;
}

void MainWindow::ValidateAutomationMenu(QMenu *menu) {
	std::unique_ptr<automation::DocumentHost> host;
	for (QAction *action : menu->actions()) {
		const QString name = action->data().toString();
		if (name.isEmpty()) continue;
		automation::Macro *macro = FindMacro(name.toStdString());
		if (!macro) continue;
		if (!host) host = MakeAutomationHost();
		if (macro->HasValidation()) action->setEnabled(macro->Validate(*host));
		if (macro->IsToggle()) action->setChecked(macro->IsActive(*host));
		action->setStatusTip(macro->Help());
	}
}

void MainWindow::RegenerateAutomationMenu() {
	if (!automation_menu_) return;
	// Remove everything but automation manager and the separator
	const QList<QAction *> items = automation_menu_->actions();
	for (int i = int(items.size()) - 1; i >= 2; --i) {
		QAction *item = items[i];
		automation_menu_->removeAction(item);
		if (QMenu *sub = item->menu()) sub->deleteLater();
		item->deleteLater();
	}

	auto macros = automation::GlobalScripts().GetMacros();
	auto local = local_scripts_->GetMacros();
	macros.insert(macros.end(), local.begin(), local.end());
	if (macros.empty()) {
		automation_menu_->addAction(T("No Automation macros loaded"))->setEnabled(false);
		return;
	}

	// Aegisub's AutomationMenu::WorkItem: a '/' in a macro's name puts it in a submenu
	struct WorkItem {
		QString displayname;
		automation::Macro *command = nullptr;
		std::vector<WorkItem> subitems;

		WorkItem *FindOrMakeSubitem(QString const &name) {
			auto sub = std::find_if(subitems.begin(), subitems.end(), [&](WorkItem const &item) { return item.displayname == name; });
			if (sub != subitems.end()) return &*sub;
			subitems.push_back({name, nullptr, {}});
			return &subitems.back();
		}

		void Sort(QCollator const &comp) {
			if (command) return;
			for (auto &sub : subitems)
				sub.Sort(comp);
			std::sort(subitems.begin(), subitems.end(), [&](WorkItem const &a, WorkItem const &b) {
				return comp.compare(a.displayname, b.displayname) < 0;
			});
		}
	};

	WorkItem top;
	for (automation::Macro *macro : macros) {
		const QStringList sections = macro->Display().split('/');
		WorkItem *parent = &top;
		for (int i = 0; i < sections.size(); ++i) {
			if (i == sections.size() - 1)
				parent->subitems.push_back({sections[i], macro, {}});
			else
				parent = parent->FindOrMakeSubitem(sections[i]);
		}
	}
	QCollator collator;
	top.Sort(collator);

	std::function<void(WorkItem const &, QMenu *)> generate = [&](WorkItem const &item, QMenu *parent) {
		for (auto const &sub : item.subitems) {
			if (sub.command) {
				QAction *action = parent->addAction(sub.displayname);
				const std::string name = sub.command->Name();
				action->setData(QString::fromStdString(name));
				action->setStatusTip(sub.command->Help());
				action->setCheckable(sub.command->IsToggle());
				connect(action, &QAction::triggered, this, [this, name] { RunMacro(name); });
			}
			else {
				QMenu *submenu = parent->addMenu(sub.displayname);
				connect(submenu, &QMenu::aboutToShow, this, [this, submenu] { ValidateAutomationMenu(submenu); });
				generate(sub, submenu);
			}
		}
	};
	generate(top, automation_menu_);
}

QDialog *MainWindow::AutomationManager() {
	if (automation_manager_) {
		automation_manager_->show();
		automation_manager_->raise();
		automation_manager_->activateWindow();
		return automation_manager_;
	}
	auto *dialog = new AutomationDialog(*local_scripts_, automation::GlobalScripts(), this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	automation_manager_ = dialog;
	dialog->show();
	return dialog;
}

QPlainTextEdit *MainWindow::editBox() const { return edit_box_; }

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
	// the picture Aegisub's menu shows beside the entry, which it takes from the command
	if (const char *icon = suble_qt::MenuIcon(name)) action->setIcon(suble_qt::Icon(icon));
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
	auto *recent = file->addMenu(T("&Recent"));
	recent->setObjectName("recent/subtitle");
	recent_menus_.push_back({recent, "Subtitle"});
	file->addSeparator();
	AddAction(file, "subtitle/properties", T("Script P&roperties..."));
	AddAction(file, "subtitle/attachment", T("A&ttachments..."));
	auto *mode_menu = file->addMenu(T("&Image Connection Mode"));
	mode_menu->setObjectName("imageMode");
	auto *mode_group = new QActionGroup(this);
	mode_group->setExclusive(true);
	for (auto const &entry : {std::pair{"image/mode/link", "&Link the Image(s)"}, std::pair{"image/mode/embed", "&Embed the Image(s)"}}) {
		QAction *a = AddAction(mode_menu, entry.first, T(entry.second), QKeySequence(), true);
		a->setCheckable(true);
		mode_group->addAction(a);
	}
	actionByName("image/mode/embed")->setChecked(true);
	AddAction(file, "tool/font_collector", T("&Fonts Collector..."));
	file->addSeparator();
	AddAction(file, "app/new_window", T("New &Window"));
	auto *exit = AddAction(file, "app/exit", T("E&xit"), QKS(Qt::CTRL | Qt::Key_Q), true);
	connect(exit, &QAction::triggered, this, &QWidget::close);

	auto *edit = AddMenu(T("&Edit"));
	AddAction(edit, "edit/undo", T("&Undo"), QKS::Undo);
	AddAction(edit, "edit/redo", T("&Redo"), QKS::Redo);
	edit->addSeparator();
	AddAction(edit, "edit/line/cut", T("Cu&t Lines"), QKS::Cut);
	AddAction(edit, "edit/line/copy", T("&Copy Lines"), QKS::Copy);
	AddAction(edit, "edit/line/paste", T("&Paste Lines"), QKS::Paste);
	AddAction(edit, "edit/line/paste/over", T("Paste Lines &Over..."), QKS(Qt::CTRL | Qt::SHIFT | Qt::Key_V));
	edit->addSeparator();
	AddAction(edit, "subtitle/find", T("&Find..."), QKS::Find);
	AddAction(edit, "subtitle/find/next", T("Find &Next"), QKS::FindNext);
	AddAction(edit, "edit/find_replace", T("Find and R&eplace..."), QKS(Qt::CTRL | Qt::Key_H));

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
	AddAction(sub, "edit/line/delete", T("&Delete Lines"), QKS(Qt::CTRL | Qt::Key_Delete));
	sub->addSeparator();
	auto *join = sub->addMenu(T("&Join Lines"));
	AddAction(join, "edit/line/join/concatenate", T("&Concatenate"));
	sub->addSeparator();
	// Aegisub's tail of the Subtitle menu: the two sort submenus, Swap, Select Lines and Select All
	struct SortEntry { const char *suffix; const char *label; };
	const SortEntry sorts[] = {
	    {"page", "By &Page"},       // Aegisub sorts by start and by end time; here both are the page
	    {"style", "By &Style"},     {"actor", "By &Actor"},
	    {"effect", "By &Effect"},   {"layer", "By &Layer"},
	};
	auto *sort_all = sub->addMenu(T("Sort All Lines"));
	auto *sort_selected = sub->addMenu(T("Sort Selected Lines"));
	for (auto const &entry : sorts) {
		AddAction(sort_all, QString("grid/sort/") + entry.suffix, T(entry.label));
		AddAction(sort_selected, QString("grid/sort/") + entry.suffix + "/selected", T(entry.label));
	}
	AddAction(sub, "grid/swap", T("S&wap Lines"));
	AddAction(sub, "tool/line/select", T("Se&lect Lines..."));
	AddAction(sub, "subtitle/select/all", T("Select &All Lines"), QKS::SelectAll);

	auto *screen = AddMenu(T("S&creen"));
	AddAction(screen, "screen/open", T("&Add Image(s)..."));
	AddAction(screen, "screen/remove", T("&Remove Selected Image(s)"));
	AddAction(screen, "screen/close", T("&Close Image(s)"));
	auto *screen_recent = screen->addMenu(T("&Recent"));
	screen_recent->setObjectName("recent/images");
	recent_menus_.push_back({screen_recent, "Images"});
	screen->addSeparator();
	AddAction(screen, "screen/detach", T("&Detach Screen"))->setCheckable(true);
	auto *zoom = screen->addMenu(T("Set &Zoom"));
	// Radio entries like Aegisub's Set Zoom: the bullet shows the current zoom (none when it is another value).
	zoom_group_ = new QActionGroup(this);
	for (auto const &entry : {std::pair{"screen/zoom/50", "&50%"}, std::pair{"screen/zoom/100", "&100%"}, std::pair{"screen/zoom/200", "&200%"}}) {
		QAction *a = AddAction(zoom, entry.first, T(entry.second));
		a->setCheckable(true);
		zoom_group_->addAction(a);
	}
	AddAction(screen, "screen/reset_pan", T("&Reset Screen Pan"));

	// The bubble commands (requirements section 9). The owner's menu list keeps them off the menu bar:
	// they live in the screen's right-click menu and in the bubble row under the screen.
	AddAction(nullptr, "bubble/add", T("Add bubble"));
	for (auto const &shape : suble::Shapes())
		AddAction(nullptr, QString("bubble/add/") + QString::fromUtf8(shape.id.data(), int(shape.id.size())),
		          T(std::string(shape.name).c_str()));
	AddAction(nullptr, "bubble/text", T("Add text for bubble"));
	AddAction(nullptr, "bubble/renumber", T("Renumber bubbles"));
	// Fitting the text into its bubble (requirements section 10)
	AddAction(nullptr, "bubble/fit", T("Fit text to bubble"));
	AddAction(nullptr, "bubble/fit_all", T("Fit all text to bubbles"));
	AddAction(nullptr, "bubble/numbers", T("Show bubble numbers"))->setCheckable(true);
	AddAction(nullptr, "bubble/linked_move", T("Linked move"))->setCheckable(true);

	// Right-click menu of the screen (Aegisub's video_context, without Copy coordinates to Clipboard).
	AddAction(nullptr, "screen/frame/save", T("Save PNG snapshot"));
	AddAction(nullptr, "screen/frame/copy", T("&Copy image to Clipboard"));
	AddAction(nullptr, "screen/frame/save/raw", T("Save PNG snapshot (no subtitles)"));
	AddAction(nullptr, "screen/frame/copy/raw", T("Copy image to Clipboard (no subtitles)"));
	AddAction(nullptr, "screen/frame/save/subs", T("Save PNG snapshot (only subtitles)"));
	AddAction(nullptr, "screen/frame/copy/subs", T("Copy image to Clipboard (only subtitles)"));

	auto *automation = AddMenu(T("A&utomation"));
	AddAction(automation, "am/manager", T("&Automation Manager..."));
	automation->addSeparator();
	automation_menu_ = automation;
	// Aegisub's CommandManager asks each entry's Validate and IsActive as the menu opens
	connect(automation, &QMenu::aboutToShow, this, [this, automation] { ValidateAutomationMenu(automation); });

	auto *view = AddMenu(T("Vie&w"));
	AddAction(view, "app/language", T("&Language..."));
	AddAction(view, "app/options", T("&Options..."));
	view->addSeparator();
	// Aegisub's three radio entries for "Subtitle/Grid/Hide Overrides"
	tags_group_ = new QActionGroup(this);
	for (auto const &entry : {std::pair<const char *, const char *>{"grid/tags/show", "Sh&ow Tags"},
	                          {"grid/tags/simplify", "S&implify Tags"},
	                          {"grid/tags/hide", "&Hide Tags"}}) {
		QAction *a = AddAction(view, entry.first, T(entry.second));
		a->setCheckable(true);
		tags_group_->addAction(a);
	}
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

namespace {

/// The page slider's ticks in the palette's text colour, as Qt's Windows 11 style draws a slider's
/// ticks (slider->palette.text()), on Fusion too. Fusion, the style on Linux desktops, draws them in its outline
/// colour, the window's colour made 40% darker: on a dark window they are darker than the window and
/// hard to see, and with keyboard focus on the slider they turn the highlight's outline colour, so
/// they change colour when the focus moves. Only Fusion's ticks are touched: everything else, and
/// where the ticks are, is Fusion's own, drawn in a pass of its own before the ticks are added.
class PageSliderStyle : public QProxyStyle {
public:
	using QProxyStyle::QProxyStyle;

	void drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter,
	                        const QWidget *widget) const override {
		const auto *slider = qstyleoption_cast<const QStyleOptionSlider *>(option);
		if (control != CC_Slider || !slider || !(slider->subControls & SC_SliderTickmarks) ||
		    baseStyle()->name().compare(QStringLiteral("fusion"), Qt::CaseInsensitive) != 0) {
			QProxyStyle::drawComplexControl(control, option, painter, widget);
			return;
		}
		QStyleOptionSlider rest(*slider);
		rest.subControls &= ~SC_SliderTickmarks;
		QProxyStyle::drawComplexControl(control, &rest, painter, widget);
		QStyleOptionSlider ticks(*slider);
		ticks.subControls = SC_SliderTickmarks;
		ticks.state &= ~(State_HasFocus | State_KeyboardFocusChange);
		// Fusion's outline is the window's colour .darker(140); a window colour 1.4 times as light
		// gives back the text colour, or as near it as a colour goes before it reaches white
		const QColor text = slider->palette.color(QPalette::Text);
		ticks.palette.setColor(QPalette::Window, text.lighter(140));
		QProxyStyle::drawComplexControl(control, &ticks, painter, widget);
	}
};

/// A toolbar separator that can be seen. Aegisub's are the native toolbar's, plain on a light window
/// and a dark one alike. Qt's Windows 11 style draws its own in the window's colour made 14% darker
/// (PE_IndicatorToolBarSeparator), which on a light window is barely there and on a dark one is not
/// there at all. So the line is drawn here, a third of the way from the window's colour to its
/// text's, which reads on either; it is worked out as it is painted, so it follows a change of theme.
class ToolbarSeparator final : public QWidget {
public:
	explicit ToolbarSeparator(QToolBar *bar) : QWidget(bar), bar_(bar) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
	}

	QSize sizeHint() const override {
		// as wide as the style's own separator, so the buttons stand as far apart as they would
		const int extent = style()->pixelMetric(QStyle::PM_ToolBarSeparatorExtent, nullptr, bar_);
		const QSize icon = bar_->iconSize();
		return bar_->orientation() == Qt::Horizontal ? QSize(extent, icon.height())
		                                             : QSize(icon.width(), extent);
	}

protected:
	void paintEvent(QPaintEvent *) override {
		const QColor window = palette().color(QPalette::Window);
		const QColor text = palette().color(QPalette::WindowText);
		auto third = [](int from, int to) { return (from * 2 + to) / 3; };
		QPainter painter(this);
		painter.setPen(QColor(third(window.red(), text.red()), third(window.green(), text.green()),
		                      third(window.blue(), text.blue())));
		const int margin = 3;   // the style's own
		if (bar_->orientation() == Qt::Horizontal) {
			const int x = width() / 2;
			painter.drawLine(x, margin, x, height() - 1 - margin);
		} else {
			const int y = height() / 2;
			painter.drawLine(margin, y, width() - 1 - margin, y);
		}
	}

private:
	QToolBar *bar_;
};

/// Let a button that was given no picture show its name, so nothing goes missing from a bar: a
/// toolbar shows pictures alone, and a button with neither picture nor text is a blank.
void ShowTheText(QToolBar *bar) {
	for (QAction *action : bar->actions()) {
		if (!action->icon().isNull()) continue;
		if (auto *button = qobject_cast<QToolButton *>(bar->widgetForAction(action)))
			button->setToolButtonStyle(Qt::ToolButtonTextOnly);
	}
}

}   // namespace

QSize MainWindow::ToolbarIconSize() {
	// Aegisub's "Toolbar Icon Size", which its toolbars read for the pictures they ask the commands
	// for (toolbar.cpp), and which it offers on the General page. 16 is its default.
	const int size = QSettings().value("app/toolbar_icon_size", 16).toInt();
	return QSize(size, size);
}

void MainWindow::BuildToolBar() {
	toolbar_ = addToolBar(T("Main"));
	toolbar_->setObjectName("mainToolBar");
	toolbar_->setMovable(false);

	// Order from the requirements, section 6. Existing menu actions are reused, and each button shows
	// the picture Aegisub's own command gives it (CMD_ICON), so the two bars read alike. The short
	// label stays on the action for a button that has no picture and for the overflow menu, and the
	// tooltip has the full name, as Aegisub's does.
	struct Entry { const char *name; const char *label; const char *full; const char *icon; };
	// In default_toolbar.json's order, with its separators (the "" entries) between the groups that
	// are left: the timing group goes entirely, and the others keep the buttons Suble has.
	static const Entry kSeparator = {nullptr, nullptr, nullptr, nullptr};
	static const Entry entries[] = {
		{"subtitle/new", "New", nullptr, "new_toolbutton"},
		{"subtitle/open", "Open", nullptr, "open_toolbutton"},
		{"subtitle/save", "Save", nullptr, "save_toolbutton"},
		kSeparator,
		{"screen/zoom/in", "Zoom +", "Zoom image in", "zoom_in_button"},
		{"screen/zoom/out", "Zoom -", "Zoom image out", "zoom_out_button"},
		kSeparator,
		{"tool/style/manager", "Styles", nullptr, "style_toolbutton"},
		{"subtitle/properties", "Script", nullptr, "properties_toolbutton"},
		{"subtitle/attachment", "Attach", "Open the attachment list", "attach_button"},
		{"tool/font_collector", "Fonts", nullptr, "font_collector_button"},
		kSeparator,
		{"am/manager", "Automation", nullptr, "automation_toolbutton"},
		kSeparator,
		{"tool/style/assistant", "Styling", nullptr, "styling_toolbutton"},
		{"tool/translation_assistant", "Translate", nullptr, "translation_toolbutton"},
		{"subtitle/spellcheck", "Spelling", nullptr, "spellcheck_toolbutton"},
		kSeparator,
		{"app/options", "Config", nullptr, "options_button"},
		{"grid/tags/cycle", "Tags", "Cycle through tag hiding modes", "toggle_tag_hiding"},
	};
	for (const auto &e : entries) {
		if (!e.name) {
			toolbar_->addWidget(new ToolbarSeparator(toolbar_))->setObjectName("toolbar/separator");
			continue;
		}
		QAction *action = actionByName(e.name);
		if (!action) action = AddAction(nullptr, e.name, T(e.full));
		QString full = e.full ? T(e.full) : action->text();
		full.remove('&');
		if (full.endsWith("...")) full.chop(3);
		action->setIconText(T(e.label));
		action->setToolTip(full);
		action->setIcon(suble_qt::Icon(e.icon));
		toolbar_->addAction(action);
	}
	ShowTheText(toolbar_);   // a button left without a picture says its name instead
	toolbar_->setIconSize(ToolbarIconSize());

	auto *toggle = actionByName("app/toggle/toolbar");
	toggle->setCheckable(true);
	toggle->setChecked(true);
	connect(toggle, &QAction::toggled, toolbar_, &QWidget::setVisible);
}

void MainWindow::BuildCentral() {
	pages_ = new QListWidget;
	pages_->setObjectName("pagesPanel");
	pages_->setViewMode(QListView::IconMode);
	pages_->setFlow(QListView::TopToBottom);
	pages_->setWrapping(false);
	pages_->setResizeMode(QListView::Adjust);
	pages_->setMovement(QListView::Static);
	pages_->setIconSize(QSize(120, 480));
	pages_->setSpacing(6);
	pages_->setSelectionMode(QAbstractItemView::ExtendedSelection);
	pages_->setContextMenuPolicy(Qt::CustomContextMenu);

	visual_tools_ = new QToolBar(T("Visual tools"));
	visual_tools_->setObjectName("visualToolsBar");
	visual_tools_->setOrientation(Qt::Vertical);
	visual_tools_->setMovable(false);
	// Aegisub's visual tools, with its own names and shortcuts (requirements section 7). Aegisub's
	// Standard sets the position on a double-click; in Suble it adds a bubble, and positioning by
	// double-click is left to the Drag tool, which Aegisub gives it as well.
	visual_group_ = new QActionGroup(this);
	struct ToolEntry {
		const char *name;
		const char *label;
		const char *help;
		QKeySequence key;
		const char *icon;
	};
	const ToolEntry tools[] = {
	    {"visual/standard", "Standard", "Standard mode, double click adds a bubble", QKeySequence("A"),
	     "visual_standard"},
	    {"visual/drag", "Drag", "Drag subtitles", QKeySequence("S"), "visual_move"},
	    {"visual/rotate/z", "Rotate Z", "Rotate subtitles on their Z axis", QKeySequence("D"),
	     "visual_rotatez"},
	    {"visual/rotate/xy", "Rotate XY", "Rotate subtitles on their X and Y axes", QKeySequence("F"),
	     "visual_rotatexy"},
	    {"visual/perspective", "Apply 3D Perspective",
	     "Rotate and shear subtitles to make them fit a given quad's perspective", QKeySequence("G"),
	     "visual_perspective"},
	    {"visual/scale", "Scale", "Scale subtitles on X and Y axes", QKeySequence("H"), "visual_scale"},
	    {"visual/clip", "Clip", "Clip subtitles to a rectangle", QKeySequence("J"), "visual_clip"},
	    {"visual/vector_clip", "Vector Clip", "Clip subtitles to a vectorial area", QKeySequence("K"),
	     "visual_vector_clip"},
	};
	for (auto const &tool : tools) {
		auto *a = AddAction(nullptr, tool.name, T(tool.label), tool.key);
		a->setCheckable(true);
		a->setEnabled(true);   // these are switches, not commands, so no on() handler enables them
		a->setToolTip(T(tool.help));
		a->setIcon(suble_qt::Icon(tool.icon));
		visual_group_->addAction(a);
		visual_tools_->addAction(a);
	}
	actionByName("visual/standard")->setChecked(true);
	ShowTheText(visual_tools_);

	// The vector clip's own bar, which Aegisub puts beside the tools while that tool is on
	// (visual_tool_vector_clip.cpp SetToolbar): drag, line and bezier; convert, insert and remove;
	// freehand and smoothed freehand.
	clip_bar_ = new QToolBar(T("Vector clip"));
	clip_bar_->setObjectName("vectorClipBar");
	clip_bar_->setOrientation(Qt::Vertical);
	clip_bar_->setMovable(false);
	clip_group_ = new QActionGroup(this);
	struct ClipEntry { const char *name; const char *label; const char *help; const char *icon; };
	const ClipEntry clip_tools[] = {
	    {"visual/vclip/drag", "Drag", "Drag control points", "visual_vector_clip_drag"},
	    {"visual/vclip/line", "Line", "Appends a line", "visual_vector_clip_line"},
	    {"visual/vclip/bicubic", "Bicubic", "Appends a bezier bicubic curve",
	     "visual_vector_clip_bicubic"},
	    {"visual/vclip/convert", "Convert", "Converts a segment between line and bicubic",
	     "visual_vector_clip_convert"},
	    {"visual/vclip/insert", "Insert", "Inserts a control point", "visual_vector_clip_insert"},
	    {"visual/vclip/remove", "Remove", "Removes a control point", "visual_vector_clip_remove"},
	    {"visual/vclip/freehand", "Freehand", "Draws a freehand shape", "visual_vector_clip_freehand"},
	    {"visual/vclip/freehand_smooth", "Freehand smooth", "Draws a smoothed freehand shape",
	     "visual_vector_clip_freehand_smooth"},
	};
	for (auto const &entry : clip_tools) {
		auto *a = AddAction(nullptr, entry.name, T(entry.label));
		a->setCheckable(true);
		a->setEnabled(true);
		a->setToolTip(T(entry.help));
		a->setIcon(suble_qt::Icon(entry.icon));
		clip_group_->addAction(a);
		clip_bar_->addAction(a);
	}
	actionByName("visual/vclip/drag")->setChecked(true);
	ShowTheText(clip_bar_);
	clip_bar_->setVisible(false);

	// The perspective tool's own bar (visual_tool_perspective.cpp SetToolbar): the surrounding
	// plane, which of the two quads a drag holds, the grid, and the \org mode, which is one button
	// that cycles rather than a group.
	persp_bar_ = new QToolBar(T("Perspective"));
	persp_bar_->setObjectName("perspectiveBar");
	persp_bar_->setOrientation(Qt::Vertical);
	persp_bar_->setMovable(false);
	struct PerspEntry { const char *name; const char *label; const char *help; bool check; const char *icon; };
	const PerspEntry persp_tools[] = {
	    {"visual/persp/plane", "Show Surrounding Plane",
	     "Toggles showing a second quad for the ambient 3D plane", true, "visual_perspective_plane"},
	    {"visual/persp/lock_outer", "Lock Outer Quad",
	     "When the surrounding plane is also visible, switches which quad is locked. If inactive, "
	     "the inner quad can only be resized without changing the perspective plane. If active, "
	     "this holds for the outer quad instead.", true, "visual_perspective_lock_outer"},
	    {"visual/persp/grid", "Show Grid", "Toggles showing a 3D grid in the visual perspective tool", true,
	     "visual_perspective_grid"},
	    {"visual/persp/orgmode", "\\org Mode: Center", "Cycles through the three \\org modes", false,
	     "visual_perspective_orgmode_center"},
	};
	for (auto const &entry : persp_tools) {
		auto *a = AddAction(nullptr, entry.name, T(entry.label));
		a->setCheckable(entry.check);
		a->setEnabled(true);
		a->setToolTip(T(entry.help));
		a->setIcon(suble_qt::Icon(entry.icon));
		persp_bar_->addAction(a);
	}
	ShowTheText(persp_bar_);
	persp_bar_->setVisible(false);

	screen_ = new ScreenWidget;
	screen_->setObjectName("screen");
	screen_->setMinimumSize(200, 150);
	screen_->SetRenderer(&renderer_);

	auto *screen_row = new QWidget;
	auto *row = new QHBoxLayout(screen_row);
	row->setContentsMargins(0, 0, 0, 0);
	row->setSpacing(0);
	auto *bars = new QWidget;
	auto *bars_column = new QVBoxLayout(bars);
	bars_column->setContentsMargins(0, 0, 0, 0);
	bars_column->setSpacing(0);
	bars_column->addWidget(visual_tools_);
	bars_column->addWidget(clip_bar_);
	bars_column->addWidget(persp_bar_);
	bars_column->addStretch(1);
	// The tools must not hold the screen open: on a short window they are squeezed and a toolbar
	// offers what does not fit through its own ">>" button, rather than the screen losing its shape.
	visual_tools_->setMinimumHeight(0);
	clip_bar_->setMinimumHeight(0);
	persp_bar_->setMinimumHeight(0);
	bars->setMinimumHeight(0);
	row->addWidget(bars);
	row->addWidget(screen_, 1);

	// Zoom drop-down and seek bar under the screen, like Aegisub's video controls.
	auto *zoom_combo = new ZoomCombo;
	zoom_box_ = zoom_combo;
	zoom_combo->on_step = [this](int direction) {
		const double units = window_scale_ / 0.125;
		// A zoom the window itself worked out -- the detached screen's, which comes from the room
		// there is -- sits a hair off a step, and a step from it has to leave it rather than round
		// back onto it, or the wheel would hold the picture at that one size for ever.
		const double a_hair = 0.02;
		const double next = direction > 0 ? std::floor(units + a_hair) + 1 : std::ceil(units - a_hair) - 1;
		ApplyScale(std::clamp(next, 1.0, 24.0) * 0.125, true);
	};
	zoom_box_->setObjectName("zoomBox");
	zoom_box_->setEditable(true);
	zoom_box_->setInsertPolicy(QComboBox::NoInsert);
	for (int i = 1; i <= 24; ++i) zoom_box_->addItem(ZoomText(i * 0.125));
	zoom_box_->setEditText(ZoomText(1.0));
	zoom_box_->setMinimumWidth(90);

	seek_ = new QSlider(Qt::Horizontal);
	seek_->setObjectName("seekBar");
	{
		// the application's style, with the ticks in the text colour on Fusion (PageSliderStyle)
		auto *style = new PageSliderStyle(QStyleFactory::create(QApplication::style()->name()));
		style->setParent(seek_);
		seek_->setStyle(style);
	}
	seek_->setEnabled(false);
	seek_->setRange(0, 0);

	auto *seek_row = new QWidget;
	auto *seek_layout = new QHBoxLayout(seek_row);
	seek_layout->setContentsMargins(0, 0, 0, 0);
	seek_layout->addWidget(seek_, 1);   // the page bar sits straight under the screen, as in Aegisub

	// The bubble row under the screen, as the owner's prototype has it: Add bubble with its shape
	// picker, the two toggles and Renumber (requirements section 9).
	bubble_button_ = new QToolButton;
	bubble_button_->setObjectName("addBubbleButton");
	bubble_button_->setText(T("Add bubble"));
	bubble_button_->setToolButtonStyle(Qt::ToolButtonTextOnly);
	bubble_button_->setPopupMode(QToolButton::MenuButtonPopup);
	auto *shape_menu = new QMenu(bubble_button_);
	for (auto const &shape : suble::Shapes())
		shape_menu->addAction(actionByName(QString("bubble/add/") +
		                                   QString::fromUtf8(shape.id.data(), int(shape.id.size()))));
	bubble_button_->setMenu(shape_menu);
	bubble_button_->setDefaultAction(actionByName("bubble/add"));

	numbers_box_ = new QCheckBox(T("Numbers"));
	numbers_box_->setObjectName("bubbleNumbersBox");
	numbers_box_->setToolTip(T("Show bubble numbers"));
	linked_move_box_ = new QCheckBox(T("Linked move"));
	linked_move_box_->setObjectName("linkedMoveBox");
	linked_move_box_->setToolTip(T("Moving a bubble moves its text line with it"));
	auto *renumber_button = new QPushButton(T("Renumber"));
	renumber_button->setObjectName("renumberButton");
	renumber_button->setAutoDefault(false);
	auto *fit_button = new QPushButton(T("Fit"));
	fit_button->setObjectName("fitButton");
	fit_button->setToolTip(T("Fit the selected text line into its bubble"));
	fit_button->setAutoDefault(false);
	auto *fit_all_button = new QPushButton(T("Fit all"));
	fit_all_button->setObjectName("fitAllButton");
	fit_all_button->setToolTip(T("Fit every text line into its bubble"));
	fit_all_button->setAutoDefault(false);

	// the toggles and Renumber travel together, so they can drop to a line of their own on a narrow screen
	bubble_extras_ = new QWidget;
	auto *extras = new QHBoxLayout(bubble_extras_);
	extras->setContentsMargins(0, 0, 0, 0);
	extras->addWidget(numbers_box_);
	extras->addWidget(linked_move_box_);
	extras->addWidget(fit_button);
	extras->addWidget(fit_all_button);
	extras->addWidget(renumber_button);
	extras->addStretch(1);

	auto *bubble_row = new QWidget;
	bubble_row->setObjectName("bubbleRow");
	auto *rows = new QVBoxLayout(bubble_row);
	rows->setContentsMargins(0, 2, 0, 2);
	rows->setSpacing(2);
	bubble_main_row_ = new QHBoxLayout;
	bubble_main_row_->setContentsMargins(0, 0, 0, 0);
	rows->addLayout(bubble_main_row_);
	bubble_extra_row_ = new QHBoxLayout;
	bubble_extra_row_->setContentsMargins(0, 0, 0, 0);
	rows->addLayout(bubble_extra_row_);
	bubble_main_row_->addWidget(bubble_button_);
	bubble_main_row_->addStretch(1);
	// Aegisub's video_box puts the zoom at the right end of the row under the bar; so does Suble
	bubble_main_row_->addWidget(zoom_box_);
	bubble_extra_row_->addWidget(bubble_extras_);
	// the row may be squeezed below what one line needs: the resize below then wraps it
	bubble_row->setMinimumWidth(1);
	bubble_row->installEventFilter(this);

	connect(numbers_box_, &QCheckBox::toggled, this, [this](bool on) {
		if (!syncing_) SetShowBubbleNumbers(on);
	});
	connect(linked_move_box_, &QCheckBox::toggled, this, [this](bool on) {
		if (!syncing_) SetLinkedMove(on);
	});
	connect(renumber_button, &QPushButton::clicked, this, [this] { RenumberBubbles(); });
	connect(fit_button, &QPushButton::clicked, this, [this] { FitText(false); });
	connect(fit_all_button, &QPushButton::clicked, this, [this] { FitText(true); });

	auto *screen_block = new QWidget;
	screen_block_ = screen_block;
	auto *col = new QVBoxLayout(screen_block);
	col->setContentsMargins(0, 0, 0, 0);
	col->setSpacing(0);
	col->addWidget(screen_row, 1);
	col->addWidget(seek_row);
	col->addWidget(bubble_row);

	// The edit box and the controls that belong to it sit beside the screen.
	page_spin_ = new QSpinBox;
	page_spin_->setObjectName("pageSpin");
	page_spin_->setRange(0, 1);
	page_spin_->setSpecialValueText("-");
	page_spin_->setToolTip(T("Page the selected line(s) belong to"));
	spacing_spin_ = new QSpinBox;
	spacing_spin_->setObjectName("spacingSpin");
	spacing_spin_->setRange(0, 10000);
	spacing_spin_->setSuffix(" px");
	spacing_spin_->setToolTip(T("Space between pages on the screen, saved in the project"));

	edit_box_ = new EditBox;
	edit_box_->setObjectName("editBox");
	edit_box_->setMinimumWidth(0);
	edit_box_->setPlaceholderText(T("Enter the text of the selected line"));

	auto *edit_panel = new QWidget;
	edit_panel->setObjectName("editPanel");
	// like Aegisub, the zoomed screen may squeeze the edit box away. (A minimum of 0 would mean "use the size hint".)
	edit_panel->setMinimumSize(1, 1);
	auto *edit_layout = new QVBoxLayout(edit_panel);
	edit_layout->setContentsMargins(4, 0, 4, 0);   // the same gap on both sides: the right one is the window edge
	auto *controls = new QHBoxLayout;
	auto *page_label = new QLabel(T("Page"));
	page_label->setBuddy(page_spin_);
	auto *spacing_label = new QLabel(T("Page spacing"));
	spacing_label->setBuddy(spacing_spin_);
	controls->addWidget(page_label);
	controls->addWidget(page_spin_);
	controls->addSpacing(12);
	controls->addWidget(spacing_label);
	controls->addWidget(spacing_spin_);
	controls->addStretch(1);
	edit_layout->addLayout(controls);

	// Aegisub's edit box controls (subs_edit_box.cpp), above the text as they are there
	edit_bar_ = new EditBar;
	edit_layout->addWidget(edit_bar_);

	// Aegisub's Show Original: the line as it was when it was picked, over the box being typed in
	original_box_ = new QPlainTextEdit;
	original_box_->setObjectName("originalBox");
	original_box_->setReadOnly(true);
	original_box_->hide();
	edit_layout->addWidget(original_box_, 1);
	edit_layout->addWidget(edit_box_, 1);
	// Revert, Clear, Clear Text and Insert Original: under the box, and hidden with Show Original off
	edit_layout->addWidget(edit_bar_->originalRow());

	grid_ = new GridView;
	grid_->setVerticalScrollMode(QAbstractItemView::ScrollPerItem);
	grid_->setMinimumHeight(1);
	grid_->setObjectName("grid");
	grid_->setSelectionBehavior(QAbstractItemView::SelectRows);
	grid_->setSelectionMode(QAbstractItemView::ExtendedSelection);
	grid_->setEditTriggers(QAbstractItemView::NoEditTriggers);
	grid_->verticalHeader()->hide();
	grid_delegate_ = new GridDelegate(grid_);
	grid_delegate_->active_row = [this] { return doc_.ActiveRow(); };
	grid_delegate_->on_current_page = [this](int row) {
		if (!screen_->PageCount()) return false;
		auto page = doc_.PageOfLine(row);
		return page && *page == screen_->CurrentPage();
	};
	grid_->setItemDelegate(grid_delegate_);
	// Aegisub's grid is tight: one line of text with a little air, and the text column takes the rest.
	grid_->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
	grid_->horizontalHeader()->setStretchLastSection(true);
	grid_->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(grid_, &QWidget::customContextMenuRequested, this, [this](QPoint pos) {
		// the line under the pointer joins the selection, as Aegisub's grid does
		const QModelIndex under = grid_->indexAt(pos);
		if (under.isValid() && !grid_->selectionModel()->isRowSelected(under.row()))
			grid_->selectRow(under.row());
		QMenu *menu = BuildGridMenu();
		menu->exec(grid_->viewport()->mapToGlobal(pos));
		delete menu;
	});
	grid_->horizontalHeader()->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(grid_->horizontalHeader(), &QWidget::customContextMenuRequested, this, [this](QPoint pos) {
		QMenu *menu = BuildGridHeaderMenu();
		menu->exec(grid_->horizontalHeader()->mapToGlobal(pos));
		delete menu;
	});

	top_split_ = new QSplitter(Qt::Horizontal);
	top_split_->addWidget(screen_block);
	top_split_->addWidget(edit_panel);
	top_split_->setStretchFactor(0, 3);
	top_split_->setStretchFactor(1, 1);
	top_split_->setChildrenCollapsible(false);
	top_split_->setCollapsible(1, true);
	// The picture keeps its size and the edit panel takes what is left, down to nothing, as Aegisub's
	// edit box does beside its video display: there the sizer refuses to shrink the box and the window
	// clips it instead. A splitter will not go below a child's own smallest size, and an explicit
	// minimum can only raise that, so the panel's width is left out of the reckoning altogether and
	// its contents are clipped exactly as Aegisub's are.
	edit_panel->setSizePolicy(QSizePolicy::Ignored, edit_panel->sizePolicy().verticalPolicy());
	connect(top_split_, &QSplitter::splitterMoved, this, [this] {
		pin_pane_ = false;   // the person set the size by hand
		QTimer::singleShot(0, this, [this] { KeepAspectRatio(true); });
	});

	right_split_ = new QSplitter(Qt::Vertical);
	right_split_->addWidget(top_split_);
	right_split_->addWidget(grid_);
	right_split_->setStretchFactor(0, 4);
	right_split_->setStretchFactor(1, 2);
	right_split_->setCollapsible(1, true);
	// the grid gives its height up the same way
	grid_->setSizePolicy(grid_->sizePolicy().horizontalPolicy(), QSizePolicy::Ignored);
	right_split_->setCollapsible(1, true);
	connect(right_split_, &QSplitter::splitterMoved, this, [this] {
		pin_pane_ = false;
		QTimer::singleShot(0, this, [this] { KeepAspectRatio(false); });
	});

	// The pages are a column of thumbnails of one width: there is nothing to drag a handle for, and
	// room past the thumbnails is room taken from the picture.
	auto *central = new QWidget;
	auto *across = new QHBoxLayout(central);
	across->setContentsMargins(0, 0, 0, 0);
	across->setSpacing(0);
	across->addWidget(pages_);
	across->addWidget(right_split_, 1);
	setCentralWidget(central);
	FitPagesPanel();
}

// ---- Wiring ----

void MainWindow::WireActions() {
	auto on = [this](QString const &name, auto fn) {
		QAction *a = actionByName(name);
		a->setEnabled(true);
		connect(a, &QAction::triggered, this, fn);
	};
	on("subtitle/new", [this] { NewDocument(); });
	on("subtitle/open", [this] { OpenDialog(); });
	on("subtitle/save", [this] { SaveDialog(false); });
	on("subtitle/save/as", [this] { SaveDialog(true); });
	on("tool/export", [this] { ExportDialogRun(); });
	on("edit/undo", [this] { doc_.Undo(); });
	on("edit/redo", [this] { doc_.Redo(); });
	on("subtitle/select/all", [this] { grid_->selectAll(); });
	auto current_page = [this]() -> std::optional<size_t> {
		return screen_->PageCount() ? std::optional<size_t>(screen_->CurrentPage()) : std::nullopt;
	};
	on("subtitle/insert/before", [this, current_page] {
		int row = doc_.ActiveRow() < 0 ? 0 : doc_.ActiveRow();
		int n = doc_.InsertLine(row, current_page());
		doc_.SetSelection({n}, n);
	});
	on("subtitle/insert/after", [this, current_page] {
		int row = doc_.ActiveRow() < 0 ? doc_.LineCount() : doc_.ActiveRow() + 1;
		int n = doc_.InsertLine(row, current_page());
		doc_.SetSelection({n}, n);
	});
	on("screen/open", [this] { OpenImagesDialog(); });
	on("screen/close", [this] { doc_.ClearPages(); });
	on("app/options", [this] { OpenOptions(); });
	on("am/manager", [this] { AutomationManager(); });
	on("image/mode/link", [this] { ChangeImageModeFromMenu(true); });
	on("image/mode/embed", [this] { ChangeImageModeFromMenu(false); });
	{
		QSettings settings;
		edit_box_->soft_line_break = settings.value("edit_box/soft_line_break", false).toBool();
		// Builds before this one saved Shift = "pans" (4) as if it were a choice: the new default replaces it once.
		if (settings.value("screen/wheel_defaults", 1).toInt() < 3) {
			// Shift+Scrolling scrolls the pages horizontally: given to everyone once, over an older setting
			settings.setValue("screen/shift_scroll_action", OptionsDialog::kDefaultWheel[2]);
			settings.setValue("screen/wheel_defaults", 3);
		}
		SetWheelActions(settings.value("screen/scroll_action", OptionsDialog::kDefaultWheel[0]).toInt(),
		                settings.value("screen/ctrl_scroll_action", OptionsDialog::kDefaultWheel[1]).toInt(),
		                settings.value("screen/shift_scroll_action", OptionsDialog::kDefaultWheel[2]).toInt());
		SetScrollStep(settings.value("interface/scroll_step", OptionsDialog::kDefaultScrollStep).toInt());
		SetShowPagesInSlider(settings.value("screen/slider_show_pages",
		                                    OptionsDialog::kDefaultShowPagesInSlider).toBool());
		SetVisualToolsAutohide(settings.value("tool/visual_autohide",
		                                      OptionsDialog::kDefaultVisualToolsAutohide).toBool());
		SetShowToolbar(settings.value("app/show_toolbar", OptionsDialog::kDefaultShowToolbar).toBool());
		// Aegisub keeps Show Original in its options and restores it at startup
		SetShowOriginal(settings.value("subtitle/show_original", false).toBool());
		SetShowBubbleNumbers(settings.value("bubble/show_numbers", true).toBool());
		SetLinkedMove(settings.value("bubble/linked_move", true).toBool());
		ApplyInterfaceStyle();
		doc_.SetUndoLevels(size_t(std::max(2, settings.value("limits/undo_levels",
		                                                     OptionsDialog::kDefaultUndoLevels).toInt())));
		model_->SetHideChar(settings.value("grid/hide_overrides_char",
		                                   QString::fromUtf8(DocumentModel::kDefaultHideChar)).toString());
		model_->SetTagMode(settings.value("grid/hide_overrides", 1).toInt());
		ShowTagMode();
	}
	on("screen/remove", [this] { RemoveSelectedPages(); });
	actionByName("screen/remove")->setEnabled(false);
	on("screen/zoom/in", [this] { ApplyScale(window_scale_ + 0.125, true); });
	on("screen/zoom/out", [this] { ApplyScale(window_scale_ - 0.125, true); });
	on("screen/zoom/50", [this] { ApplyScale(0.5, true); });
	on("screen/zoom/100", [this] { ApplyScale(1.0, true); });
	on("screen/zoom/200", [this] { ApplyScale(2.0, true); });
	on("screen/reset_pan", [this] { ResetContentZoom(); });

	// The bubble commands (requirements section 9)
	on("bubble/add", [this] { AddBubble(CurrentShape(), menu_point_); });
	for (auto const &shape : suble::Shapes()) {
		const QString name = QString("bubble/add/") +
		                     QString::fromUtf8(shape.id.data(), int(shape.id.size()));
		suble::Shape const *picked = &shape;
		on(name.toUtf8().constData(), [this, picked] {
			QSettings().setValue("bubble/shape",
			                     QString::fromUtf8(picked->id.data(), int(picked->id.size())));
			AddBubble(*picked, menu_point_);
		});
	}
	on("bubble/text", [this] { AddTextForBubble(); });
	on("bubble/renumber", [this] { RenumberBubbles(); });
	on("bubble/fit", [this] { FitText(false); });
	on("bubble/fit_all", [this] { FitText(true); });
	on("bubble/numbers", [this] { SetShowBubbleNumbers(!show_bubble_numbers_); });
	on("bubble/linked_move", [this] { SetLinkedMove(!linked_move_); });
	// The snapshots of the screen (Aegisub video/frame/save and video/frame/copy).
	auto snapshot = [this](bool raw, bool subs_only) {
		const QString path = SaveSnapshot(raw, subs_only);
		if (path.isEmpty()) statusBar()->showMessage(T("Could not save the snapshot"), 5000);
		else statusBar()->showMessage(T("Snapshot saved: %1").arg(QDir::toNativeSeparators(path)), 5000);
	};
	on("screen/frame/save", [snapshot] { snapshot(false, false); });
	on("screen/frame/save/raw", [snapshot] { snapshot(true, false); });
	on("screen/frame/save/subs", [snapshot] { snapshot(false, true); });
	on("screen/frame/copy", [this] { CopyImageToClipboard(false, false); });
	on("screen/frame/copy/raw", [this] { CopyImageToClipboard(true, false); });
	on("screen/frame/copy/subs", [this] { CopyImageToClipboard(false, true); });
	// Aegisub default hotkeys: video/zoom/in and video/zoom/out.
	actionByName("screen/zoom/in")->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Plus));
	actionByName("screen/zoom/out")->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Minus));
	on("edit/line/delete", [this] { doc_.DeleteLines(doc_.Selection()); });

	// Edit > Cut/Copy/Paste Lines (Aegisub edit.cpp): when a text box has the focus they act on its text,
	// otherwise on the selected lines.
	auto text_focus = [] () -> QWidget * {
		QWidget *w = QApplication::focusWidget();
		return (qobject_cast<QLineEdit *>(w) || qobject_cast<QPlainTextEdit *>(w) || qobject_cast<QTextEdit *>(w)) ? w : nullptr;
	};
	on("edit/line/copy", [this, text_focus] {
		if (auto *w = text_focus()) {
			if (auto *p = qobject_cast<QPlainTextEdit *>(w)) p->copy();
			else if (auto *l = qobject_cast<QLineEdit *>(w)) l->copy();
			else if (auto *t = qobject_cast<QTextEdit *>(w)) t->copy();
			return;
		}
		QGuiApplication::clipboard()->setText(QString::fromStdString(suble::CopyLines(doc_)));
	});
	on("edit/line/cut", [this, text_focus] {
		if (auto *w = text_focus()) {
			if (auto *p = qobject_cast<QPlainTextEdit *>(w)) p->cut();
			else if (auto *l = qobject_cast<QLineEdit *>(w)) l->cut();
			else if (auto *t = qobject_cast<QTextEdit *>(w)) t->cut();
			return;
		}
		std::string text = suble::CutLines(doc_);
		if (!text.empty()) QGuiApplication::clipboard()->setText(QString::fromStdString(text));
	});
	on("edit/line/paste", [this, text_focus] {
		if (auto *w = text_focus()) {
			if (auto *p = qobject_cast<QPlainTextEdit *>(w)) p->paste();
			else if (auto *l = qobject_cast<QLineEdit *>(w)) l->paste();
			else if (auto *t = qobject_cast<QTextEdit *>(w)) t->paste();
			return;
		}
		suble::PasteLines(doc_, QGuiApplication::clipboard()->text().toStdString());
	});
	edit_box_->on_paste_lines = [this](QString const &text) {
		return suble::PasteDialogueLines(doc_, text.toStdString());
	};
	on("edit/line/paste/over", [this] {
		const std::string clip = QGuiApplication::clipboard()->text().toStdString();
		if (clip.empty() || doc_.Selection().empty()) return;
		PasteOverDialog dialog(PasteOverDialog::Load(), this);
		if (dialog.exec() != QDialog::Accepted) return;
		PasteOverDialog::Save(dialog.Fields());
		suble::PasteOver(doc_, clip, dialog.Fields());
	});
	on("subtitle/properties", [this] { ScriptPropertiesDialog(); });
	on("tool/style/manager", [this] { StylesManager(); });
	on("grid/tags/show", [this] { SetTagMode(0); });
	on("grid/tags/simplify", [this] { SetTagMode(1); });
	on("grid/tags/hide", [this] { SetTagMode(2); });
	on("grid/tags/cycle", [this] { SetTagMode((model_->TagMode() + 1) % 3); });
	on("app/new_window", [this] { NewWindow(); });
	on("tool/style/assistant", [this] { StylingAssistant(); });
	on("subtitle/attachment", [this] { AttachmentsDialog(doc_, this).exec(); });
	on("subtitle/open/charset", [this] { OpenWithCharset(); });
	on("subtitle/open/autosave", [this] { OpenAutosaved(); });
	on("subtitle/spellcheck", [this] { SpellCheck(); });
	on("tool/font_collector", [this] {
		FontsCollectorDialog(doc_, path_.isEmpty() ? QString() : QFileInfo(path_).absolutePath(), this).exec();
	});
	on("tool/translation_assistant", [this] { TranslationAssistant(); });
	on("screen/detach", [this] { DetachScreen(!detached_); });
	on("app/about", [this] { AboutDialog(this).exec(); });
	on("app/log", [this] { ShowLog(); });
	on("app/language", [this] { ChangeLanguage(); });
	// Aegisub opens these in the browser (help/contents opens the manual); Suble's live in its repository.
	on("help/contents", [this] { OpenUrl("https://github.com/Takcsik24/Suble/tree/master/docs"); });
	on("help/website", [this] { OpenUrl("https://github.com/Takcsik24/Suble"); });
	on("help/bugs", [this] { OpenUrl("https://github.com/Takcsik24/Suble/issues"); });
	on("app/updates", [this] { OpenUrl("https://github.com/Takcsik24/Suble/releases"); });
	on("edit/line/duplicate", [this] { suble::DuplicateLines(doc_); });
	on("edit/line/join/concatenate", [this] { suble::JoinConcatenate(doc_); });
	on("grid/swap", [this] { suble::SwapLines(doc_); });
	// Sorting, as Aegisub's grid sort commands do it. Its "by start time" and "by end time" are one
	// entry here, since a line's times are the page it is on and nothing else.
	struct SortCommand { const char *suffix; bool (*comp)(AssDialogue const &, AssDialogue const &); };
	const SortCommand sort_commands[] = {
	    {"page", &AssFile::CompStart},   {"style", &AssFile::CompStyle},
	    {"actor", &AssFile::CompActor},  {"effect", &AssFile::CompEffect},
	    {"layer", &AssFile::CompLayer},
	};
	for (auto const &entry : sort_commands) {
		auto comp = entry.comp;
		on(QString("grid/sort/") + entry.suffix, [this, comp] { doc_.SortLines(comp); });
		on(QString("grid/sort/") + entry.suffix + "/selected",
		   [this, comp] { doc_.SortLines(comp, doc_.Selection()); });
	}
	on("tool/line/select", [this] { ShowSelectLines(); });
	on("subtitle/find", [this] { ShowSearch(false); });
	on("edit/find_replace", [this] { ShowSearch(true); });
	on("subtitle/find/next", [this] { FindNext(); });
	for (auto const &entry : recent_menus_) {
		QMenu *menu = entry.first;
		connect(menu, &QMenu::aboutToShow, this, [this] { RefreshRecentMenus(); });
	}
	RefreshRecentMenus();
	connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, [this] { UpdateUi(); });

	edit_box_->on_commit = [this] { NextLineCreate(); };
	connect(edit_box_, &QPlainTextEdit::textChanged, this, [this] {
		if (syncing_) return;
		int row = doc_.ActiveRow();
		if (row < 0) return;
		std::string text = edit_box_->toPlainText().toStdString();
		AssDialogue *line = doc_.Line(row);
		if (line && line->Text.get() == text) return;
		doc_.SetLineText(row, text, "edit:" + std::to_string(row));
	});
	// The screen, the pages panel and the seek bar stay in step.
	screen_->on_page_changed = [this](size_t page) {
		if (grid_ && GridDelegate::HighlightsCurrentPage()) grid_->viewport()->update();
		const bool guard = syncing_;
		syncing_ = true;
		SetPanelCurrent(int(page));
		seek_->setValue(int(page));
		syncing_ = guard;
	};
	screen_->on_zoom_wheel = [this](int steps, QPoint at) { ZoomContent(steps, at); };
	// Aegisub SCALE_VIDEO: the window zoom moves by 12.5% per notch
	screen_->on_resize_wheel = [this](int steps) { ApplyScale(window_scale_ + 0.125 * steps, true); };
	screen_->on_resized = [this] {
		if (!detached_) {
			FitWidest();
			return;
		}
		// A window the person has resized takes the picture back into its own hands, where a zoom the
		// window had no room for had left it at that zoom. The desktop answering our own resize does
		// not: that one carries the size this zoom already ended at. A picture zoomed by hand with
		// Ctrl and the wheel keeps its size through either, as Aegisub's preserveContentSize does,
		// until Reset Screen Pan.
		if (detached_zoom_held_ && screen_->viewport()->size() != detached_view_) {
			detached_zoom_held_ = false;
			fit_active_ = true;
		}
		FitDetached();
		detached_view_ = screen_->viewport()->size();
	};
	screen_->on_scale_changed = [this](double) { ShowZoom(); };   // like Aegisub the box shows the window zoom only
	// The fields of the line, as Aegisub's edit box sets them: on every selected line at once.
	edit_bar_->on_comment = [this](bool on) {
		ApplyToSelection([on](AssDialogue *line) { line->Comment = on; }, "comment change");
	};
	edit_bar_->on_style = [this](QString const &style) {
		const std::string value = style.toStdString();
		ApplyToSelection([&value](AssDialogue *line) { line->Style = value; }, "style change");
	};
	edit_bar_->on_actor = [this](QString const &actor) {
		const std::string value = actor.toStdString();
		ApplyToSelection([&value](AssDialogue *line) { line->Actor = value; }, "actor change");
	};
	edit_bar_->on_effect = [this](QString const &effect) {
		const std::string value = effect.toStdString();
		ApplyToSelection([&value](AssDialogue *line) { line->Effect = value; }, "effect change");
	};
	edit_bar_->on_layer = [this](int layer) {
		ApplyToSelection([layer](AssDialogue *line) { line->Layer = layer; }, "layer change");
	};
	edit_bar_->on_margin = [this](int which, int value) {
		static const char *const kDescriptions[3] = {"left margin change", "right margin change",
		                                             "vertical margin change"};
		ApplyToSelection([which, value](AssDialogue *line) { line->Margin[which] = value; },
		                 kDescriptions[which]);
	};
	edit_bar_->on_edit_style = [this] { EditLineStyle(); };
	edit_bar_->on_next_line = [this] { NextLineCreate(); };
	// The tag buttons, as Aegisub's edit/style/* commands set them at the cursor.
	edit_bar_->on_toggle_style = [this](int which) {
		static bool AssStyle::*const kFields[4] = {&AssStyle::bold, &AssStyle::italic, &AssStyle::underline,
		                                           &AssStyle::strikeout};
		static const char *const kTags[4] = {"\\b", "\\i", "\\u", "\\s"};
		static const char *const kDescriptions[4] = {"toggle bold", "toggle italic", "toggle underline",
		                                             "toggle strikeout"};
		const auto selection = EditBoxSelection();
		const int shift = suble::ToggleOverrideTag(doc_, kFields[which], kTags[which], kDescriptions[which],
		                                           selection.first, selection.second);
		SetEditBoxSelection(selection.first + shift, selection.second + shift);
	};
	edit_bar_->on_colour = [this](int which) { PickTagColour(which); };
	// Aegisub's only hotkeys in the edit box besides Enter: Alt+1 to Alt+4 for the four colours
	for (int i = 0; i < 4; ++i) {
		auto *shortcut = new QShortcut(QKeySequence(QKeyCombination(Qt::AltModifier,
		                                                           Qt::Key(Qt::Key_1 + i))), edit_box_);
		shortcut->setContext(Qt::WidgetShortcut);
		connect(shortcut, &QShortcut::activated, this, [this, i] { PickTagColour(i); });
	}
	edit_bar_->on_font = [this] { PickTagFont(); };
	edit_bar_->on_show_original = [this](bool on) { SetShowOriginal(on); };
	// The row Show Original brings with it (Aegisub's bottom_sizer).
	edit_bar_->on_revert = [this] {
		const std::string text = initial_text_;
		ApplyToActiveLine([&text](AssDialogue *line) { line->Text = text; }, "revert line");
	};
	edit_bar_->on_clear = [this] {
		ApplyToActiveLine([](AssDialogue *line) { line->Text = ""; }, "clear line");
	};
	edit_bar_->on_clear_text = [this] {
		ApplyToActiveLine([](AssDialogue *line) {
			std::string kept;
			for (auto const &block : line->ParseTags())
				if (block->GetType() != AssBlockType::PLAIN) kept += block->GetText();
			line->Text = kept;
		}, "clear line");
	};
	edit_bar_->on_insert_original = [this] {
		const auto selection = EditBoxSelection();
		const std::string text = initial_text_;
		ApplyToActiveLine([&](AssDialogue *line) {
			std::string const &current = line->Text.get();
			const size_t from = std::min<size_t>(size_t(selection.first), current.size());
			const size_t to = std::min<size_t>(size_t(selection.second), current.size());
			line->Text = current.substr(0, from) + text + current.substr(to);
		}, "insert original");
	};

	screen_->on_hover = [this](bool over) {
		screen_hovered_ = over;
		ApplyVisualToolsVisibility();
	};
	connect(zoom_box_, QOverload<int>::of(&QComboBox::activated), this, [this](int i) { ApplyScale((i + 1) * 0.125, true); });
	connect(zoom_box_->lineEdit(), &QLineEdit::returnPressed, this, [this] {
		QString text = zoom_box_->currentText();
		text.remove('%');
		bool ok = false;
		double percent = text.trimmed().toDouble(&ok);
		if (ok && percent > 0) ApplyScale(percent / 100.0, true);
		else {
			ShowZoom();
		}
	});
	connect(pages_, &QListWidget::customContextMenuRequested, this, [this](QPoint pos) {
		QMenu *menu = BuildPagesMenu();
		menu->exec(pages_->viewport()->mapToGlobal(pos));
		delete menu;
	});
	screen_->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(screen_, &QWidget::customContextMenuRequested, this, [this](QPoint pos) {
		// Add bubble puts it where the screen was clicked, as the owner's prototype does
		menu_point_ = screen_->PointOnPage(screen_->viewport()->mapFrom(screen_, pos));
		QMenu *menu = BuildScreenMenu();
		menu->exec(screen_->mapToGlobal(pos));
		delete menu;
		menu_point_.reset();
	});
	// Double-click in Standard mode: a bubble gets its text line, empty space gets a new bubble.
	// In the Position tool it sets the active line's position, as Aegisub's Standard tool does.
	screen_->on_double_click = [this](size_t page, QPointF point) {
		if (tools_.CurrentTool() == VisualTools::Tool::Drag) {
			tools_.DoubleClick(page, point * ScriptUnits(page));
			return;
		}
		if (tools_.CurrentTool() != VisualTools::Tool::Standard) return;
		const int row = BubbleAt(page, point);
		if (row >= 0) AddTextForBubble(row);
		else AddBubble(CurrentShape(), std::pair{page, point});
	};
	screen_->on_press = [this](size_t page, QPointF point, QPoint view) {
		// Ctrl snaps a rotation to 30 degrees and Shift holds one axis, as in Aegisub
		const auto keys = QApplication::keyboardModifiers();
		tools_.SetModifiers(keys & Qt::ControlModifier, keys & Qt::ShiftModifier, keys & Qt::AltModifier);
		return tools_.Press(page, point * ScriptUnits(page), QPointF(view));
	};
	screen_->on_drag = [this](QPointF point, QPoint view) {
		const auto keys = QApplication::keyboardModifiers();
		tools_.SetModifiers(keys & Qt::ControlModifier, keys & Qt::ShiftModifier, keys & Qt::AltModifier);
		tools_.Move(point * ScriptUnits(screen_->CurrentPage()), QPointF(view));
	};
	screen_->on_release = [this] {
		tools_.Release();
		LoadEditBox();   // the box was left alone while the drag ran
	};
	for (auto *action : visual_group_->actions())
		connect(action, &QAction::toggled, this, [this](bool on) { if (on) ApplyVisualTool(); });
	for (auto *action : clip_group_->actions())
		connect(action, &QAction::toggled, this, [this](bool on) { if (on) ApplyClipMode(); });
	// the tool goes back to dragging by itself when a freehand shape is done; the bar follows it
	tools_.on_clip_mode = [this](VisualTools::ClipMode mode) {
		const QString name = ClipModeAction(mode);
		if (QAction *action = actionByName(name)) action->setChecked(true);
	};
	// The perspective tool's bar: three toggles, and one button that cycles the \org mode
	// (visual_tool_perspective.cpp OnSubTool).
	for (const char *name : {"visual/persp/plane", "visual/persp/lock_outer", "visual/persp/grid"})
		connect(actionByName(name), &QAction::toggled, this, [this](bool) { ApplyPerspSettings(); });
	connect(actionByName("visual/persp/orgmode"), &QAction::triggered, this, [this] {
		persp_org_ = (((persp_org_ >> 4) + 1) % 3) << 4;
		ApplyPerspSettings();
	});
	LoadPerspSettings();
	// Aegisub starts with the screen in its own window again when it was left that way, and detaches
	// as soon as there is something to show (`FrameMain::OnVideoOpen`).
	detach_wanted_ = QSettings().value("screen/detached/enabled", false).toBool();
	actionByName("screen/detach")->setEnabled(false);   // until there are pages to show
	connect(pages_, &QListWidget::itemSelectionChanged, this, [this] {
		actionByName("screen/remove")->setEnabled(!pages_->selectedItems().isEmpty());
	});
	connect(page_spin_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
		if (syncing_ || value < 1) return;
		// A bubble and its text belong on the same page, so with linked move on the whole group goes,
		// whichever of its lines is picked -- the same rule as dragging one about (section 9).
		const std::vector<int> rows =
		    linked_move_ ? suble::GroupRows(doc_.Ass(), doc_.Selection()) : doc_.Selection();
		doc_.SetLinesPage(rows, size_t(value - 1));
		// The move is an edit of the lines, so the screen does not follow the selection for it (that
		// would make typing jump); the panel and the seek bar are brought along here instead.
		const bool guard = syncing_;
		syncing_ = true;
		SetPanelCurrent(value - 1);
		seek_->setValue(value - 1);
		syncing_ = guard;
		screen_->ScrollToPage(size_t(value - 1));
	});
	connect(spacing_spin_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
		if (syncing_) return;
		doc_.SetPageSpacing(value);
	});
	connect(pages_, &QListWidget::currentRowChanged, this, [this](int row) {
		if (syncing_ || row < 0) return;
		syncing_ = true;
		seek_->setValue(row);
		syncing_ = false;
		screen_->ScrollToPage(size_t(row));
	});
	connect(seek_, &QSlider::valueChanged, this, [this](int value) {
		if (syncing_) return;
		syncing_ = true;
		SetPanelCurrent(value);
		syncing_ = false;
		screen_->ScrollToPage(size_t(value));
	});
	connect(grid_->selectionModel(), &QItemSelectionModel::selectionChanged, this,
	        [this] { SyncSelectionToDocument(); });
	connect(grid_->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
	        [this] { SyncSelectionToDocument(); });
}

void MainWindow::OnDocumentChanged(suble::DocumentChange const &change) {
	using Kind = suble::DocumentChange::Kind;
	const bool guard = syncing_;
	syncing_ = true;
	model_->Refresh(change);
	syncing_ = guard;
	if (change.kind != Kind::LineText && change.kind != Kind::Saved) SyncSelectionFromDocument();
	if (change.kind == Kind::Everything || change.kind == Kind::Pages) RefreshPages();
	if (change.kind != Kind::Selection && change.kind != Kind::Saved) RefreshOverlay(change.rows);
	// what the tools draw follows the lines and the selection both: which feature is a selected
	// line's, whose \fscx and \fscy the scale guides show, where a rotation ring sits
	if (change.kind != Kind::Saved) RefreshToolMarks();
	if (change.kind != Kind::LineText && change.kind != Kind::Saved) FollowSelection();
	LoadEditBox();
	UpdateUi();
	if (grid_) grid_->viewport()->update();   // the border follows the line the caret is on
	// the widths follow the content, so they are measured again when the lines change
	if (change.kind == Kind::Everything || change.kind == Kind::LineStructure ||
	    change.kind == Kind::LineText || change.kind == Kind::Styles)
		ApplyGridColumns();
	// What is wrong with the lines follows them (requirements section 11). The styles are what the
	// text is measured against, so a change to them starts the measuring over.
	if (change.kind == Kind::Everything || change.kind == Kind::Styles) fit_check_.reset();
	if (change.kind == Kind::Everything || change.kind == Kind::LineStructure ||
	    change.kind == Kind::LineText || change.kind == Kind::Styles)
		RefreshWarnings();
	// Aegisub option "App/Auto/Save on Every Change" (subs_controller.cpp): it saves the file itself
	// after every change, once the project has a name.
	if (change.kind != Kind::Selection && change.kind != Kind::Saved && !path_.isEmpty() &&
	    doc_.IsModified() && !saving_every_change_ &&
	    QSettings().value("autosave/every_change", OptionsDialog::kDefaultAutosaveEveryChange).toBool()) {
		saving_every_change_ = true;
		SaveFile(path_);
		saving_every_change_ = false;
	}
}

void MainWindow::SyncSelectionToDocument() {
	if (syncing_) return;
	std::vector<int> rows;
	for (QModelIndex const &i : grid_->selectionModel()->selectedRows()) rows.push_back(i.row());
	int active = grid_->selectionModel()->currentIndex().row();
	if (active < 0 && !rows.empty()) active = rows.front();
	syncing_ = true;
	doc_.SetSelection(std::move(rows), active);
	syncing_ = false;
	FollowSelection();
	LoadEditBox();
	UpdateUi();
}

void MainWindow::FollowSelection() {
	// Scroll the screen to the page of the active line.
	int row = doc_.ActiveRow();
	if (row < 0 || screen_->PageCount() == 0) return;
	auto page = doc_.PageOfLine(row);
	if (!page || *page >= screen_->PageCount() || *page == screen_->CurrentPage()) return;
	const bool guard = syncing_;
	syncing_ = true;
	screen_->ScrollToPage(*page);
	SetPanelCurrent(int(*page));
	seek_->setValue(int(*page));
	syncing_ = guard;
}

void MainWindow::RefreshOverlay(std::vector<int> const &rows) {
	RefreshBubbleMarks();   // the number boxes follow the bubbles that are there now
	if (screen_->PageCount() == 0) return;
	renderer_.SetScript(doc_.ScriptText());
	// an edit to known lines can only stale their own pages, and rendering a page is the dear part
	std::set<size_t> pages;
	for (int row : rows) {
		const auto page = doc_.PageOfLine(row);
		if (!page) { pages.clear(); break; }
		pages.insert(*page);
	}
	if (rows.empty() || pages.empty()) screen_->InvalidateOverlays();
	else for (size_t page : pages) screen_->InvalidateOverlay(page);
}

static QPixmap MakeThumbnail(QImage const &img) {
	// 120 px wide. A tall strip (webtoon) shows as much of its top as fits in 480 px instead of a sliver.
	const int w = 120, max_h = 480;
	if (img.isNull()) return QPixmap();
	const int source_h = std::min(img.height(), std::max(1, max_h * img.width() / w));
	QImage top = img.copy(0, 0, img.width(), source_h);
	return QPixmap::fromImage(top.scaledToWidth(w, Qt::SmoothTransformation));
}

void MainWindow::FitPagesPanel() {
	// As wide as a thumbnail and its number, and no wider: the scroll bar, the frame and the spacing
	// on either side are what is left to add.
	int widest = 136;   // what RefreshPages gives an item
	for (int row = 0; row < pages_->count(); ++row)
		widest = std::max(widest, pages_->item(row)->sizeHint().width());
	const int bar = pages_->verticalScrollBar()->sizeHint().width();
	pages_->setFixedWidth(widest + 2 * pages_->spacing() + 2 * pages_->frameWidth() + bar);
}

void MainWindow::RefreshPages() {
	auto const &pages = doc_.Proj().pages;
	// Cache key: name plus a hash of the data, so two projects with equal entry names never mix up.
	QStringList sources;
	for (size_t i = 0; i < pages.size(); ++i) {
		QString key = QString::fromStdString(pages[i].source);
		if (auto const *file = doc_.FindPageFile(i)) {
			QByteArray head = QByteArray::fromRawData(file->data.data(), int(std::min<size_t>(file->data.size(), 65536)));
			key += "|" + QString::number(file->data.size()) + "|" + QString::number(qHash(head));
		}
		sources << key;
	}
	if (sources == last_sources_ && screen_->PageCount() == pages.size()) {
		// Same pages: only the spacing can have changed.
		screen_->SetPageSpacing(doc_.PageSpacing());
		UpdateLineControls();
		return;
	}
	last_sources_ = sources;

	std::vector<QImage> images;
	std::vector<suble::Page> sizes;
	QHash<QString, QImage> used;
	int missing = 0;
	for (size_t i = 0; i < pages.size(); ++i) {
		QString key = sources[int(i)];
		QImage img = image_cache_.value(key);
		if (img.isNull()) {
			if (auto const *file = doc_.FindPageFile(i))
				img = QImage::fromData(reinterpret_cast<const uchar *>(file->data.data()), int(file->data.size()));
			else if (!pages[i].embedded && load_linked_images_)
				img = QImage(key);
		}
		used.insert(key, img);
		// Images left unread on purpose are not missing (Aegisub "App/Auto/Load Linked Files").
		if (img.isNull() && !pages[i].embedded && load_linked_images_) ++missing;
		images.push_back(img);
		sizes.push_back({pages[i].width, pages[i].height});
	}
	image_cache_ = used;   // drops images of pages that are gone
	missing_images_ = missing;

	const bool guard = syncing_;
	syncing_ = true;
	pages_->clear();
	for (size_t i = 0; i < images.size(); ++i) {
		auto *item = new QListWidgetItem(QString::number(i + 1));
		QPixmap thumb = MakeThumbnail(images[i]);
		item->setIcon(QIcon(thumb));
		item->setSizeHint(QSize(136, (thumb.isNull() ? 60 : thumb.height()) + 28));
		item->setTextAlignment(Qt::AlignHCenter);
		pages_->addItem(item);
	}
	FitPagesPanel();
	seek_->setEnabled(images.size() > 1);
	seek_->setRange(0, images.empty() ? 0 : int(images.size()) - 1);
	ApplySliderTicks();
	const bool first_pages = screen_->PageCount() == 0;
	screen_->SetPageSpacing(doc_.PageSpacing());
	screen_->SetPages(std::move(images), std::move(sizes));
	if (first_pages) ApplyDefaultZoom();
	else FitWidest();
	if (screen_->PageCount()) {
		SetPanelCurrent(int(screen_->CurrentPage()));
		seek_->setValue(int(screen_->CurrentPage()));
	}
	syncing_ = guard;
	actionByName("screen/close")->setEnabled(!pages.empty());
	// Aegisub's video/detach needs a video open (`validator_video_loaded`), it detaches by itself when
	// one is opened and the setting is on (`FrameMain::OnVideoOpen`), and when the video is closed the
	// window goes but the setting stays on, so the next video opens detached again.
	actionByName("screen/detach")->setEnabled(!pages.empty());
	if (!pages.empty() && detach_wanted_ && !detached_) DetachScreen(true);
	else if (pages.empty() && detached_) {
		DetachScreen(false);
		detach_wanted_ = true;
		QSettings().setValue("screen/detached/enabled", true);
	}
	// Aegisub's snapshot commands need a video; here they need a page.
	for (const char *name : {"screen/frame/save", "screen/frame/copy", "screen/frame/save/raw",
	                         "screen/frame/copy/raw", "screen/frame/save/subs", "screen/frame/copy/subs"})
		actionByName(name)->setEnabled(!pages.empty());
	renderer_.SetScript(doc_.ScriptText());
	screen_->InvalidateOverlays();
	RefreshBubbleMarks();
	UpdateLineControls();
}

void MainWindow::SetPanelCurrent(int row) {
	QModelIndex index = pages_->model()->index(row, 0);
	if (!index.isValid()) return;
	auto *sm = pages_->selectionModel();
	sm->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
	// A single selection follows the screen; a multiple selection stays as the person made it.
	if (sm->selectedIndexes().size() <= 1) sm->select(index, QItemSelectionModel::ClearAndSelect);
}

void MainWindow::UpdateLineControls() {
	const bool guard = syncing_;
	syncing_ = true;
	const int pages = int(doc_.Proj().pages.size());
	page_spin_->setRange(0, std::max(1, pages));
	int row = doc_.ActiveRow();
	auto page = row >= 0 ? doc_.PageOfLine(row) : std::nullopt;
	page_spin_->setValue(page && int(*page) < pages ? int(*page) + 1 : 0);
	page_spin_->setEnabled(pages > 0 && !doc_.Selection().empty());
	spacing_spin_->setValue(doc_.PageSpacing());
	syncing_ = guard;
}

void MainWindow::ShowZoom() {
	if (zoom_group_) {
		zoom_group_->setExclusive(false);
		for (auto const &entry : {std::pair{"screen/zoom/50", 0.5}, std::pair{"screen/zoom/100", 1.0}, std::pair{"screen/zoom/200", 2.0}})
			actionByName(entry.first)->setChecked(std::abs(window_scale_ - entry.second) < 1e-9);
		zoom_group_->setExclusive(true);
	}
	// The text and the selected item must agree, or the mouse wheel over the drop-down steps from a stale item.
	QSignalBlocker block(zoom_box_);
	const int index = int(std::lround(window_scale_ / 0.125)) - 1;
	if (index >= 0 && index < zoom_box_->count() && std::abs(window_scale_ - (index + 1) * 0.125) < 1e-9) zoom_box_->setCurrentIndex(index);
	else {
		zoom_box_->setCurrentIndex(-1);
		zoom_box_->setEditText(ZoomText(window_scale_));
	}
}

void MainWindow::ApplyScale(double scale, bool resize_pane, std::optional<QPoint> anchor, bool squeeze) {
	if (!std::isfinite(scale) || scale <= 0) return;
	window_scale_ = std::clamp(scale, 0.125, 10.0);
	screen_->SetScale(window_scale_ * content_zoom_, anchor);
	ShowZoom();
	FitWidest();
	if (!resize_pane) return;
	pane_zoom_ = window_scale_;
	ApplyPaneSize(pane_zoom_, squeeze);
	// Only a zoom the person asked for can send the fit away, and only while the pane cannot take it:
	// a window too small for the zoom it happens to be at still opens with the widest page fitted,
	// which is what the setting is for. Stepping back down hands the fit back -- at the zoom the pane
	// first ran out of room at, or anywhere below it, rather than only at a zoom the pane can take
	// whole. On a window small enough that even the default zoom is more than the pane can give, that
	// second reading never came true and the fit stayed away for good once a zoom had sent it off.
	if (!pane_capped_)
		fit_overridden_ = false;
	else if (!fit_overridden_) {
		fit_overridden_ = true;
		pane_cap_zoom_ = window_scale_;
	} else if (window_scale_ < pane_cap_zoom_ - 0.001)
		fit_overridden_ = false;
	FitWidest();
}

QSize MainWindow::ConfiguredScreenSize() const {
	QSettings settings;
	return {std::max(100, settings.value("screen/width", OptionsDialog::kDefaultScreenWidth).toInt()),
	        std::max(100, settings.value("screen/height", OptionsDialog::kDefaultScreenHeight).toInt())};
}

int MainWindow::ApplyPaneSize(double zoom, bool squeeze) {
	// The Screen width and Screen height options are the pane at 50% zoom (Aegisub's pane is the video size times
	// the zoom): the pane scales with the zoom and keeps their aspect ratio.
	const QSize base = ConfiguredScreenSize();
	return ApplyPaneSizePx(base.width() * zoom / 0.5, base.height() * zoom / 0.5, squeeze);
}

int MainWindow::ApplyPaneSizePx(double w, double h, bool squeeze) {
	if (detached_) {
		// The screen has a window of its own, and Aegisub sizes that window to the picture rather than
		// fitting the picture into a pane. The width wanted is the widest page at this zoom, which is
		// Aegisub's video size at its zoom; the height follows the configured aspect, since a page can
		// be taller than any display and the window is held to the display anyway.
		const QSize page = DetachedPageSize();
		if (page.isEmpty()) return int(w);
		const double asked = window_scale_;
		const double want_w = page.width() * asked;
		// The window is sized in several passes, with the desktop's answer to each taken in between, and
		// the picture is set to the zoom that was asked for before any of it -- a zoom it does not
		// always end at. Painting is held off until it has all settled, so that the person sees the one
		// change rather than the picture at the asked zoom and the window half way to its size.
		const bool painting = detached_screen_ && detached_screen_->updatesEnabled();
		if (painting) detached_screen_->setUpdatesEnabled(false);
		auto paint_again = qScopeGuard([this, painting] {
			if (!painting || !detached_screen_) return;
			detached_screen_->setUpdatesEnabled(true);
			// Everything in the window is drawn again, and the picture area asked for by itself: it
			// scrolls, so it keeps its own account of what is dirty, and the pieces that moved while
			// nothing was being drawn are not in it -- a strip of the page where it used to end would
			// stay on screen under the new one.
			detached_screen_->update();
			screen_->viewport()->update();
		});
		// The window's own measure in the direction the fit hangs on, taken before any of this: the
		// width where the widest page is being fitted across, and otherwise whichever of the two the
		// page runs out of room in first. That is what says afterwards whether the window gave the
		// picture anything, and the window is asked rather than the room inside it because a zoom
		// brings scroll bars in and out, which moves the room about on its own.
		const bool by_width = FitBindsWidth();
		const int had = !detached_screen_ ? 0
		                : by_width        ? detached_screen_->width()
		                                  : detached_screen_->height();
		// The picture goes to the zoom first and the window is measured after, or the scroll bars that
		// come and go with the zoom would take their room out of the window afterwards and leave the
		// picture a little short of it.
		content_zoom_ = 1.0;
		fit_active_ = false;   // the zoom says how big the picture is until this is settled below
		screen_->SetScale(asked);
		// The window is asked for the room the page wants at this zoom, as Aegisub asks for the video's
		// size times the zoom (`FitClientSizeToVideo`). A page is far taller than it is wide, so that
		// height is often more than any display has; the window is held to the display rather than
		// asked for less, so that a zoom down still shortens the window to the page.
		ResizeDetachedTo(want_w, page.height() * asked);
		window_scale_ = asked;
		screen_->SetScale(asked);
		ShowZoom();
		// The window takes what it can of the room the zoom asked for, and the picture then goes back
		// to filling it with the box saying what the window gave, not what was asked for. That is
		// Aegisub's detached window: with `freeSize` the display fills the window and `PositionVideo`
		// works the zoom out afresh from the client size (`windowZoomValue = content_height / vidH`),
		// which is why a step up from 87.5% in a maximised window reads the 90.5% that fills the
		// display rather than the 100% it asked for.
		// Where the window gave the picture nothing at all for it -- maximised and already filling the
		// display, or as narrow as the row under the picture allows -- the zoom is not thrown away: the
		// picture takes it and runs past the window, scrolling and panning, exactly as the docked
		// picture runs past a pane that has taken all the room there is. So the window grows first and
		// the picture grows after, which is the order the docked screen works in. It is then a picture
		// sized by hand, and the window stops saying how big it is until the person sizes the window
		// themselves or Reset Screen Pan hands it back (Aegisub's `reset_pan`), which also means the
		// window's own resize event, arriving once the desktop has thought about it, cannot undo it.
		// Where the window did not move in that direction, it had nothing to give -- it is maximised
		// and already filling the display, or as narrow as the row under the picture allows -- and the
		// zoom is the picture's to take. Moving the other way counts for nothing: a window that only
		// narrowed while the picture is short of height is no nearer to showing the zoom.
		const double fit_now = DetachedFit();
		const int now = !detached_screen_ ? 0
		                : by_width        ? detached_screen_->width()
		                                  : detached_screen_->height();
		const bool gave_nothing = std::abs(now - had) <= 2;
		detached_zoom_held_ = fit_now > 0 && gave_nothing && std::abs(asked - fit_now) > 0.02;
		fit_active_ = !detached_zoom_held_;
		if (fit_active_) FitDetached();
		// What the window was left at, so that the resize the desktop sends back for this very zoom is
		// not taken for the person reaching for the window's edge, which does fit the picture again.
		detached_view_ = screen_->viewport()->size();
		return int(want_w);
	}
	// w x h is the size of the picture area (the viewport), like Aegisub's video display: without the frame, the
	// scroll bars, the visual tools and the seek bar around it.
	const int total = top_split_->width();
	const int all = right_split_->height();
	if (total <= 0 || all <= 0) return int(w);
	QWidget *block = top_split_->widget(0);
	auto chrome = [&] {
		// A splitter gives its children their new geometry at once, but a layout inside one of them
		// only catches up on a posted LayoutRequest, so the picture would be measured one step behind
		// and every pass would correct a size that had already changed.
		if (block->layout()) block->layout()->activate();
		// and the row inside it, or the screen would be measured one step behind: a layout nested in
		// a widget only catches up on a posted event, which does not arrive while this is working
		if (screen_->parentWidget() && screen_->parentWidget()->layout())
			screen_->parentWidget()->layout()->activate();
		QWidget *view = screen_->viewport();
		return QSize(std::max(0, block->width() - view->width()), std::max(0, top_split_->height() - view->height()));
	};
	QSize room = chrome();
	// what was asked for, before the room in the window cuts it down: a window resize puts the pane
	// back to this, so a spell in a small window does not shrink it for good
	pane_target_ = QSize(int(std::lround(w)), int(std::lround(h)));
	pane_trace_.clear();
	pane_trace_ << QString("in %1x%2 squeeze=%3 total=%4 all=%5 room=%6x%7")
	                   .arg(w).arg(h).arg(squeeze).arg(total).arg(all).arg(room.width()).arg(room.height());
	last_pane_wanted_ = QSize(int(std::lround(w)), int(std::lround(h)));
	// The picture is not made smaller to fit the window, as Aegisub's docked display is not: it pins
	// itself to its zoom's size, minimum and maximum alike, and whatever is left of the window goes
	// to the edit box, down to nothing at all. Too small a window therefore shows part of the page,
	// with the scroll bars to reach the rest, and the way to make it smaller is to zoom out.
	// The splitter handles take room and the scroll bars can appear or disappear when the size changes, so the
	// picture area is measured after each try and the sizes corrected until it is the wanted size.
	// How much the screen may take. Dragging the splitter is the person's own doing and may push the
	// edit panel right out of the window, as Aegisub's splitter lets them. Sizing the pane by itself
	// (pages opened, a zoom step, the window resized) leaves the panel and the grid the room they ask
	// for, as Aegisub's sizer does, and the picture is cropped by the pane instead of taking it; what
	// was asked for is kept in pane_target_, so a wider window gives the picture its size back.
	int most_left = total, most_top = all;
	if (!squeeze || screen_->PageCount() == 0) {
		most_left = std::max(50, total - std::max(120, top_split_->widget(1)->minimumSizeHint().width()));
		most_top = std::max(50, all - std::max(40, right_split_->widget(1)->minimumSizeHint().height()));
	}
	int left = std::min(most_left, int(std::lround(w)) + room.width());
	int top = std::min(most_top, int(std::lround(h)) + room.height());
	// The edit panel stands beside the picture, so the top row has to be tall enough for it too: its
	// own boxes and buttons have a size, and a row of them cut off is worse than a picture with room
	// to spare above and below it, which is what the screen gets when the panel asks for more.
	top = std::min(most_top, std::max(top, top_split_->widget(1)->minimumSizeHint().height()));

	for (int pass = 0; pass < 6; ++pass) {
		top_split_->setSizes({left, total - left});
		right_split_->setSizes({top, all - top});
		chrome();   // lays the block out
		const QSize view = screen_->viewport()->size();
		const int dx = int(std::lround(w)) - view.width(), dy = int(std::lround(h)) - view.height();
		pane_trace_ << QString("pass%1 view %2x%3 asked left=%4 got %5 block %6 screen %7").arg(pass)
		                   .arg(view.width()).arg(view.height()).arg(left)
		                   .arg(top_split_->sizes().value(0)).arg(block->width()).arg(screen_->width());
		if (dx == 0 && dy == 0) break;
		const int new_left = std::clamp(left + dx, 0, most_left), new_top = std::clamp(top + dy, 0, most_top);
		if (new_left == left && new_top == top) break;
		left = new_left;
		top = new_top;
	}
	// Whether the pane could give the picture the room this zoom asked for, judged by the room it
	// ended up with rather than by the sum beforehand, which is a pixel or two out when what sits
	// round the picture changes with the size. Until it cannot, the pane grows with the zoom and the
	// widest page keeps fitting it; past that, the zoom is the only thing left that can grow, so the
	// picture runs past the pane.
	pane_capped_ = int(std::lround(w)) - screen_->viewport()->width() > 2;

	return int(std::lround(w));
}

void MainWindow::KeepAspectRatio(bool from_width) {
	// The person dragged a splitter: the other side of the pane follows so the aspect ratio stays.
	if (adjusting_pane_ || detached_ || screen_->PageCount() == 0) return;
	adjusting_pane_ = true;
	QWidget *block = top_split_->widget(0);
	if (block->layout()) block->layout()->activate();
	const QSize base = ConfiguredScreenSize();
	const double ratio = double(base.width()) / base.height();
	double w = screen_->viewport()->width(), h = screen_->viewport()->height();
	if (from_width) h = w / ratio;
	else w = h * ratio;
	ApplyPaneSizePx(w, h, true);
	adjusting_pane_ = false;
}

void MainWindow::ZoomContent(int steps, QPoint anchor) {
	// Aegisub: contentZoom *= 1 + 0.125 per notch, limited to 12.5%..1000%, around the mouse position.
	content_zoom_ = std::clamp(content_zoom_ * (1 + 0.125 * steps), 0.125, 10.0);
	fit_active_ = false;   // a manual zoom pauses the automatic fit until Reset Screen Pan
	screen_->SetScale(window_scale_ * content_zoom_, anchor);
}

void MainWindow::ResetContentZoom() {
	// Aegisub video/reset_pan: content zoom back to 1 and the picture back to its place; window zoom stays.
	// Suble also puts the splitters back: the screen gets the size from the options, with their aspect ratio.
	content_zoom_ = 1.0;
	screen_->SetScale(window_scale_);
	screen_->horizontalScrollBar()->setValue(0);
	fit_overridden_ = false;
	detached_zoom_held_ = false;
	if (detached_) {
		// Aegisub's reset_pan puts the picture back in the hands of the free-size display, which fills
		// the window with it again; there is no pane here to take a size back from.
		fit_active_ = true;
		FitDetached();
		if (screen_->PageCount()) screen_->ScrollToPage(screen_->CurrentPage());
		return;
	}
	pane_zoom_ = window_scale_;
	pin_pane_ = true;   // Reset Screen Pan takes the size back from the options
	ApplyPaneSize(pane_zoom_, window_scale_ > DefaultZoom());
	fit_active_ = true;
	FitWidest();
	if (screen_->PageCount()) screen_->ScrollToPage(screen_->CurrentPage());
}

bool MainWindow::FitWidestOn() const {
	return QSettings().value("screen/fit_widest", true).toBool();
}

void MainWindow::FitWidest() {
	// Detached, the window is what says how big the picture is, and it is not held to 100%: that is
	// FitDetached's business, and this fit, which only ever zooms out, would pull the picture back.
	if (detached_) return;
	if (fitting_ || !fit_active_ || screen_->PageCount() == 0 || !FitWidestOn()) return;
	const int room = screen_->viewport()->width();
	if (room <= 0) return;
	fitting_ = true;
	// Zoom out only (never above 100%): the widest page just fits the screen. The window zoom stays what it is.
	// It is never taken below the zoom that was asked for once the pane has run out of room, though:
	// a zoom asking for more than the pane can take grows the picture past it and scrolls it, as
	// Aegisub's does, and stepping back down to a zoom the pane can take fits the widest page again.
	const double total = fit_overridden_ ? std::max(screen_->FitScale(room), window_scale_)
	                                     : screen_->FitScale(room);
	content_zoom_ = total / window_scale_;
	screen_->SetScale(total);
	screen_->horizontalScrollBar()->setValue(0);
	fitting_ = false;
}

void MainWindow::FitDetached() {
	// Detached, Aegisub's display is in "free size" mode: it fills the window, and the window is what
	// says how big the picture is. `PositionVideo`'s free-size branch works the zoom out from the room
	// there is -- `windowZoomValue = content_height / vidH` -- and writes it into the zoom box, so the
	// box follows the window rather than the other way about. Docked it is the other way about, the
	// pane taking the size the zoom gives it. The pages are as tall as they like and scroll, so here it
	// is their width that the window's room is measured against.
	//
	// A picture the person has sized themselves is left alone, which is what Aegisub's
	// `preserveContentSize` does while a content zoom is active: a Ctrl+wheel zoom, or a zoom the
	// window could not grow far enough for, keeps its size until Reset Screen Pan hands the picture
	// back to the window.
	// Not while the window is being given a size for a zoom: the picture is that zoom's business then,
	// and a layout pass in the middle of it would fit the picture to a window still on its way.
	if (!detached_ || fitting_ || resizing_pane_ || !fit_active_ || screen_->PageCount() == 0) return;
	const double fit = DetachedFit();
	if (fit <= 0) return;
	fitting_ = true;
	window_scale_ = std::clamp(fit, 0.125, 10.0);
	content_zoom_ = 1.0;
	screen_->SetScale(window_scale_);
	screen_->horizontalScrollBar()->setValue(0);
	ShowZoom();
	fitting_ = false;
}

QSize MainWindow::DetachedPageSize() const {
	// Aegisub's free-size display fits one video frame; the page the window is showing stands for it.
	QSize page = screen_->PageSize(screen_->CurrentPage());
	if (page.isEmpty()) page = screen_->PageSize(0);
	// With "aligning the widest image to the screen" on it is the widest page the window is sized
	// from, as the docked screen's zoom is (ScreenWidget::FitScale works from WidestPage), so the
	// window keeps one width through all of them and a narrower page simply sits in it. The height
	// stays the page's own, so the window still comes down for a short page.
	if (FitWidestOn()) {
		const long long widest = screen_->WidestPage();
		if (widest > 0) page.setWidth(int(widest));
	}
	return page;
}

bool MainWindow::FitBindsWidth() const {
	// Which way round the fit is reckoned: across, when the widest page is being fitted to the window
	// -- that setting is about the width and nothing else -- and otherwise whichever of the two the
	// page runs out of room in first, as Aegisub's letterboxing does.
	const QSize page = DetachedPageSize();
	if (page.isEmpty()) return true;
	if (FitWidestOn()) return true;
	const QSize room = screen_->viewport()->size();
	return double(room.width()) / page.width() <= double(room.height()) / page.height();
}

double MainWindow::DetachedFit() const {
	const QSize page = DetachedPageSize();
	const int room_w = screen_->viewport()->width(), room_h = screen_->viewport()->height();
	if (page.isEmpty() || room_w <= 0 || room_h <= 0) return 0;
	// With "aligning the widest image to the screen" on, it is the page's width the window fits, as the
	// docked screen does, and the page scrolls below. With it off the whole page is fitted in and the
	// side that runs out first decides, which is how Aegisub letterboxes its frame into a free-size
	// display: wider than the video it leaves room to the left and right, taller than it above and below.
	const double by_width = double(room_w) / page.width();
	return FitWidestOn() ? by_width : std::min(by_width, double(room_h) / page.height());
}

void MainWindow::ResizeDetachedTo(double w, double h) {
	QDialog *window = detached_screen_.data();
	if (!window || resizing_pane_ || !std::isfinite(w) || !std::isfinite(h)) return;
	QWidget *view = screen_->viewport();
	if (view->width() <= 0 || view->height() <= 0) return;
	// Aegisub grows the window by as much as the picture wants over what the window gives it now
	// (`top->SetSize(top->GetSize() + newViewportSize / scale_factor - cs)`), so everything else in the
	// window -- the tools bar, the seek bar, the zoom box -- keeps the room it has.
	// Aegisub does not hold this one to the display: a zoom that wants more room than the display has
	// makes the window larger than the display, and the picture goes on growing as it does docked,
	// where it grows past the pane. Only the window's place when it opens is held to the display.
	// A maximised window is sized like any other, and stays maximised while it is: the desktop lets a
	// maximised window be given a size without taking it out of maximised, which is what wxWidgets'
	// SetSize does and therefore what Aegisub's detached video window does -- a smaller zoom brings
	// the window down to the picture and the restore button stays as it was. Qt's QWidget::resize does
	// not do that: on a maximised window it only records the size as the window's normal geometry and
	// leaves the window where it is, so the picture would be the only thing that shrank, standing in a
	// window still filling the display. The window of the desktop underneath is asked instead, which
	// is the same call wx makes. A maximised window keeps its top left corner, the display's own, so
	// there is nothing to move afterwards.
	const bool stays_put = window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen);
	QWindow *handle = window->windowHandle();
	auto size_to = [&](QSize wanted) {
		if (stays_put && handle) {
			const QSize before = window->size();
			handle->setGeometry(QRect(window->geometry().topLeft(), wanted));
			// The desktop answers a size it was given with a resize of its own, and the passes below
			// measure the picture, so that answer has to arrive before the next one is worked out.
			// Nothing of the person's is taken in while this runs, and the fit is held off by
			// resizing_pane_, as it is for every pass here.
			QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
			if (window->size() != before) return;
			// Some desktops refuse a size for a maximised window outright. There it has to leave
			// maximised to take one, which Qt does by itself for a plain resize.
		}
		window->resize(wanted);
	};
	resizing_pane_ = true;
	// What is round the picture -- the tools bar, the scroll bars, the seek bar -- does not keep the
	// same width as the window changes, so the step is taken again until the picture has the room it
	// asked for, the way the docked pane is settled.
	for (int pass = 0; pass < 6; ++pass) {
		// Never narrower than what sits under the picture needs: that row wraps to a second line when
		// it is squeezed, and the line it takes comes out of the picture, so the window would end up
		// shorter than the picture asked for. A window wider than the picture simply leaves room at
		// its sides, as Aegisub's does.
		// Aegisub does not hold the window to the display: `FitClientSizeToVideo` asks for the video's
		// size at the zoom and lets the window be larger than the display, with the picture growing
		// along with it, and only the place the window opens at is held there. A maximised window is
		// the one that is held: it stays maximised while it is sized, so it is still the desktop's own
		// window filling the screen, and growing it would push its bottom row -- the seek bar at the
		// left, the zoom box at the right -- off the screen with nothing on screen to bring it back.
		// There the window stops at the display and the zoom stops with it, the box falling back to
		// what the window shows.
		const QRect room_on = (window->screen() ? window->screen() : QGuiApplication::primaryScreen())
		                          ->availableGeometry();
		// A window already larger than that is left as large as it is -- only growing one past the
		// display is stopped.
		const int tallest =
		    stays_put ? std::max({1, window->height(),
		                          room_on.height() - (window->frameGeometry().height() - window->height())})
		              : QWIDGETSIZE_MAX;
		const int widest =
		    stays_put ? std::max({1, window->width(),
		                          room_on.width() - (window->frameGeometry().width() - window->width())})
		              : QWIDGETSIZE_MAX;
		// Never ask for a size the window would refuse: the refusal comes back as a resize of its own
		// once the layout has caught up, and that would be taken for the person reaching for the
		// window's edge and would fit the picture again, undoing the zoom. Asking only for what the
		// window will take leaves the picture to keep the zoom, smaller than the window.
		// As narrow as the window can be made, not as narrow as the row under the picture would like:
		// that row wraps to a second line when it is squeezed, the way it does in the docked pane, and
		// the passes here give the window back the height the wrap took. Holding the window at the
		// row's unwrapped width instead would stop a zoom down early and leave the picture standing in
		// a window wider than it needs, where the docked pane keeps coming down with the picture.
		const int narrowest =
		    std::max(screen_block_->minimumSizeHint().width(), window->minimumSizeHint().width());
		const int shortest = std::max(1, window->minimumSizeHint().height());
		const QSize wanted(std::clamp(window->width() + int(std::lround(w)) - view->width(),
		                              narrowest, std::max(narrowest, widest)),
		                   std::clamp(window->height() + int(std::lround(h)) - view->height(),
		                              shortest, tallest));
		if (wanted == window->size()) break;
		size_to(wanted.expandedTo(QSize(1, 1)));
		// A row that reflows or a scroll bar that comes and goes asks for its new room by posting a
		// layout request, which would otherwise only be answered once this is over and would then take
		// that room out of the picture; delivering them here keeps the measurement honest.
		// Every layout request there is, not only this window's and the picture block's: the row under
		// the picture wraps to a second line of its own accord, and it posts that to itself, so
		// leaving its request in the queue measures the window before the wrap and takes the wrapped
		// line's height for the picture's.
		QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
		if (window->layout()) window->layout()->activate();
		if (screen_block_->layout()) screen_block_->layout()->activate();
		if (screen_->parentWidget() && screen_->parentWidget()->layout())
			screen_->parentWidget()->layout()->activate();
		if (std::abs(view->width() - int(std::lround(w))) <= 1 &&
		    std::abs(view->height() - int(std::lround(h))) <= 1)
			break;
	}
	resizing_pane_ = false;
	// A window we made larger ourselves still belongs on the display. One that is maximised is there
	// by the desktop's own doing and must not be moved, or it would come away from the corner it
	// keeps; but a desktop that made it leave maximised to take a size puts it where it likes, and
	// the corner the maximised window had -- the display's own -- is where Aegisub's lands.
	if (stays_put && !(window->windowState() & Qt::WindowMaximized))
		window->move(DetachedRoom(window).topLeft());
	if (!(window->windowState() & Qt::WindowMaximized)) KeepDetachedOnDisplay(window);
}

double MainWindow::DefaultZoom() const {
	return (QSettings().value("interface/default_zoom", kDefaultZoomIndex).toInt() + 1) * 0.125;
}

void MainWindow::ApplyDefaultZoom() {
	content_zoom_ = 1.0;
	fit_active_ = true;
	fit_overridden_ = false;
	// Aegisub's "Default Zoom" option (here 50% unless changed in Options), or smaller when the picture is
	// wider than the screen. The screen itself gets the size from the options.
	if (screen_->PageCount() == 0) return;
	const double wanted = DefaultZoom();
	pane_zoom_ = wanted;
	const int pane_w = ApplyPaneSize(wanted, false);
	if (FitWidestOn()) {
		// The window zoom is the default zoom (50%) and the pane has that size; the content zoom fits the widest image.
		ApplyScale(wanted, false);
		return;
	}
	const int room = pane_w - screen_->verticalScrollBar()->sizeHint().width();
	ApplyScale(room > 0 ? std::min(wanted, screen_->FitScale(room)) : wanted, false);
}

bool MainWindow::RemoveSelectedPages() {
	std::vector<size_t> rows;
	for (QListWidgetItem *item : pages_->selectedItems()) rows.push_back(size_t(pages_->row(item)));
	if (rows.empty()) return false;
	doc_.RemovePages(std::move(rows));
	return true;
}

QString MainWindow::ScreenshotFolder() const {
	// Aegisub save_snapshot: the option is a path token or a path. "?pages" is the folder of the page image
	// (Aegisub's "?video"); with embedded images there is no such folder, so it falls back to "?script",
	// as Aegisub does for dummy video. An undecidable folder becomes the home folder.
	QString option = QSettings().value("path/screenshot",
	                                   QString::fromLatin1(OptionsDialog::kDefaultScreenshotPath)).toString();
	if (option.isEmpty()) option = QString::fromLatin1(OptionsDialog::kDefaultScreenshotPath);
	auto page_folder = [this]() -> QString {
		auto const &pages = doc_.Proj().pages;
		const size_t index = screen_->CurrentPage();
		if (index >= pages.size() || pages[index].embedded) return QString();
		return QFileInfo(QString::fromStdString(pages[index].source)).absolutePath();
	};
	QString folder;
	if (option.startsWith('?')) {
		if (option.startsWith("?pages")) folder = page_folder();
		if (folder.isEmpty() && (option.startsWith("?pages") || option.startsWith("?script")))
			folder = path_.isEmpty() ? QString() : QFileInfo(path_).absolutePath();
		if (folder.isEmpty())
			folder = paths::DecodeString(option.startsWith("?pages") || option.startsWith("?script")
			                             ? QStringLiteral("?user") : option);
		if (folder.isEmpty() || folder == "/" || folder == "\\")
			folder = QDir::homePath();
	}
	else if (option == ".") folder = QDir::currentPath();
	else {
		QDir dir(option);
		folder = dir.isAbsolute() ? option : QDir(paths::DecodeString(QStringLiteral("?user"))).filePath(option);
	}
	return folder;
}

QString MainWindow::SaveSnapshot(bool raw, bool subs_only) {
	const size_t index = screen_->CurrentPage();
	QImage image = screen_->RenderPage(index, raw, subs_only);
	if (image.isNull()) return QString();
	QString folder = ScreenshotFolder();
	if (folder.isEmpty()) folder = QDir::homePath();
	QDir().mkpath(folder);
	// Aegisub names the file after the video: <stem>_<counter>_<frame>.png, counting from 1 in each run.
	auto const &pages = doc_.Proj().pages;
	QString stem;
	if (index < pages.size()) stem = QFileInfo(QString::fromStdString(pages[index].source)).completeBaseName();
	if (stem.isEmpty() && !path_.isEmpty()) stem = QFileInfo(path_).completeBaseName();
	if (stem.isEmpty()) stem = "suble";
	QString path;
	do {
		path = QDir(folder).filePath(QString("%1_%2_%3.png").arg(stem)
		                             .arg(snapshot_count_++, 3, 10, QChar('0')).arg(index));
	} while (QFileInfo::exists(path));
	if (!image.save(path, "PNG")) return QString();
	return path;
}

bool MainWindow::CopyImageToClipboard(bool raw, bool subs_only) {
	QImage image = screen_->RenderPage(screen_->CurrentPage(), raw, subs_only);
	if (image.isNull()) return false;
	QGuiApplication::clipboard()->setImage(image);
	return true;
}

QMenu *MainWindow::BuildGridMenu() {
	// Aegisub's grid_context, without the entries that need video, audio or time (requirements section 6).
	// Aegisub labels a few of them differently here than in the menu bar, so these are entries of their
	// own that set off the shared command.
	auto *menu = new QMenu(this);
	auto add = [this, menu](const char *name, QString const &text = QString()) {
		QAction *shared = actionByName(name);
		QAction *item = menu->addAction(text.isEmpty() ? shared->text() : text);
		item->setEnabled(shared->isEnabled());
		connect(item, &QAction::triggered, shared, &QAction::trigger);
	};
	add("subtitle/insert/before", T("&Insert (before)"));
	add("subtitle/insert/after", T("Insert (after)"));
	menu->addSeparator();
	add("edit/line/duplicate");
	menu->addSeparator();
	add("grid/swap");
	add("edit/line/join/concatenate", T("&Join (concatenate)"));
	menu->addSeparator();
	add("edit/line/cut");
	add("edit/line/copy");
	add("edit/line/paste");
	add("edit/line/paste/over");
	menu->addSeparator();
	add("edit/line/delete");
	return menu;
}

QMenu *MainWindow::BuildScreenMenu() {
	// Aegisub's video_context menu, without Copy coordinates to Clipboard, with the two bubble entries
	// the owner's list puts first (requirements section 6).
	auto *menu = new QMenu(this);
	auto *shapes = menu->addMenu(T("Add bubble"));
	for (auto const &shape : suble::Shapes())
		shapes->addAction(actionByName(QString("bubble/add/") +
		                               QString::fromUtf8(shape.id.data(), int(shape.id.size()))));
	menu->addAction(actionByName("bubble/text"));
	menu->addAction(actionByName("bubble/fit"));
	menu->addSeparator();
	menu->addAction(actionByName("screen/frame/save"));
	menu->addAction(actionByName("screen/frame/copy"));
	menu->addSeparator();
	menu->addAction(actionByName("screen/frame/save/raw"));
	menu->addAction(actionByName("screen/frame/copy/raw"));
	menu->addSeparator();
	menu->addAction(actionByName("screen/frame/save/subs"));
	menu->addAction(actionByName("screen/frame/copy/subs"));
	menu->addSeparator();
	menu->addAction(actionByName("screen/reset_pan"));
	return menu;
}

QMenu *MainWindow::BuildPagesMenu() {
	auto *menu = new QMenu(this);
	menu->addAction(actionByName("screen/open"));
	menu->addAction(actionByName("screen/remove"));
	return menu;
}

void MainWindow::SyncSelectionFromDocument() {
	const bool guard = syncing_;
	syncing_ = true;
	QItemSelection selection;
	for (int row : doc_.Selection())
		selection.select(model_->index(row, 0), model_->index(row, DocumentModel::ColumnCount - 1));
	grid_->selectionModel()->select(selection, QItemSelectionModel::ClearAndSelect);
	if (doc_.ActiveRow() >= 0) {
		grid_->selectionModel()->setCurrentIndex(model_->index(doc_.ActiveRow(), 0), QItemSelectionModel::NoUpdate);
		grid_->scrollTo(model_->index(doc_.ActiveRow(), 0));
	}
	syncing_ = guard;
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event) {
	// The bubble row keeps everything on one line while there is room, and lets the toggles and
	// Renumber drop below when the screen is narrow, as the edit bar does with its own groups.
	if (event->type() == QEvent::Resize && bubble_extras_ && watched->objectName() == "bubbleRow") {
		auto *row = static_cast<QWidget *>(watched);
		const int needed = zoom_box_->sizeHint().width() + bubble_button_->sizeHint().width() +
		                   bubble_extras_->sizeHint().width() + 20;
		const bool split = bubble_extra_row_->indexOf(bubble_extras_) >= 0;
		bool moved = false;
		if (split && row->width() > needed) {
			bubble_extra_row_->removeWidget(bubble_extras_);
			bubble_main_row_->insertWidget(1, bubble_extras_);   // beside Add bubble, before the stretch
			moved = true;
		}
		else if (!split && row->width() < needed) {
			bubble_main_row_->removeWidget(bubble_extras_);
			bubble_extra_row_->addWidget(bubble_extras_);
			moved = true;
		}
		// The row is under the screen, so taking a line or giving one back changes how much height
		// is left for the picture. The sizing ran before this and measured the row as it was, so it
		// runs again once the layout has settled, or the picture keeps a shape nobody asked for.
		if (moved && !detached_ && screen_->PageCount() > 0 && !resizing_pane_) {
			resizing_pane_ = true;
			QTimer::singleShot(0, this, [this] {
				resizing_pane_ = false;
				PinPaneSize();
			});
		}
	}
	return QMainWindow::eventFilter(watched, event);
}

void MainWindow::ApplyToSelection(std::function<void(AssDialogue *)> const &change,
                                  std::string const &description) {
	std::vector<int> rows = doc_.Selection();
	if (rows.empty()) {
		const int row = doc_.ActiveRow();
		if (row < 0) return;
		rows.push_back(row);
	}
	bool changed = false;
	for (int row : rows) {
		if (AssDialogue *line = doc_.Line(row)) {
			change(line);
			changed = true;
		}
	}
	if (!changed) return;
	doc_.Commit(description, suble::DocumentChange::Kind::LineText, rows);
}

void MainWindow::ApplyToActiveLine(std::function<void(AssDialogue *)> const &change,
                                   std::string const &description) {
	const int row = doc_.ActiveRow();
	AssDialogue *line = row >= 0 ? doc_.Line(row) : nullptr;
	if (!line) return;
	doc_.Edit();
	change(line);
	doc_.Commit(description, suble::DocumentChange::Kind::LineText, {row});
}

void MainWindow::NextLineCreate() {
	// Aegisub grid/line/next/create: go to the next line, creating one after the last line.
	const int row = doc_.ActiveRow();
	if (row < 0) return;
	const int next = row + 1;
	if (next < doc_.LineCount()) doc_.SetSelection({next}, next);
	else {
		const int created = doc_.InsertLine(next, std::nullopt);   // same style and page as the last line
		doc_.SetSelection({created}, created);
	}
}

double MainWindow::ScriptUnits(size_t page) const {
	auto const &pages = doc_.Proj().pages;
	if (page >= pages.size()) return 1;
	return suble::ScriptUnitsPerPixel(doc_.Ass(), pages[page].width);
}

void MainWindow::ApplyVisualTool() {
	using Tool = VisualTools::Tool;
	Tool tool = Tool::Standard;
	if (actionByName("visual/drag")->isChecked()) tool = Tool::Drag;
	else if (actionByName("visual/rotate/z")->isChecked()) tool = Tool::RotateZ;
	else if (actionByName("visual/rotate/xy")->isChecked()) tool = Tool::RotateXY;
	else if (actionByName("visual/perspective")->isChecked()) tool = Tool::Perspective;
	else if (actionByName("visual/scale")->isChecked()) tool = Tool::Scale;
	else if (actionByName("visual/clip")->isChecked()) tool = Tool::Clip;
	else if (actionByName("visual/vector_clip")->isChecked()) tool = Tool::VectorClip;
	tools_.SetTool(tool);
	tools_.linked_move = linked_move_;
	if (clip_bar_) clip_bar_->setVisible(tool == Tool::VectorClip);
	if (persp_bar_) persp_bar_->setVisible(tool == Tool::Perspective);
	RefreshToolMarks();
}

namespace {
using ClipMode = VisualTools::ClipMode;
const struct { const char *name; ClipMode mode; } kClipModes[] = {
    {"visual/vclip/drag", ClipMode::Drag},
    {"visual/vclip/line", ClipMode::Line},
    {"visual/vclip/bicubic", ClipMode::Bicubic},
    {"visual/vclip/convert", ClipMode::Convert},
    {"visual/vclip/insert", ClipMode::Insert},
    {"visual/vclip/remove", ClipMode::Remove},
    {"visual/vclip/freehand", ClipMode::Freehand},
    {"visual/vclip/freehand_smooth", ClipMode::FreehandSmooth},
};
}

QString MainWindow::ClipModeAction(VisualTools::ClipMode mode) {
	for (auto const &entry : kClipModes)
		if (entry.mode == mode) return QLatin1String(entry.name);
	return QLatin1String("visual/vclip/drag");
}

void MainWindow::ShowSearch(bool with_replace) {
	// Aegisub keeps one dialog per window and raises it again; a new one each time would lose what
	// was typed, so the one already open is brought forward.
	SearchDialog *&held = with_replace ? replace_dialog_ : find_dialog_;
	if (held) {
		held->show();
		held->raise();
		held->activateWindow();
		return;
	}
	auto *dialog = new SearchDialog(doc_, search_, with_replace, this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	held = dialog;
	connect(dialog, &QObject::destroyed, this, [this, with_replace] {
		(with_replace ? replace_dialog_ : find_dialog_) = nullptr;
	});
	// the caret in the edit box is where a search carries on from, in bytes as the engine counts
	dialog->caret = [this] {
		const QTextCursor cursor = edit_box_->textCursor();
		const QString text = edit_box_->toPlainText();
		return suble::SearchReplaceEngine::Caret{
		    size_t(text.left(cursor.selectionStart()).toUtf8().size()),
		    size_t(text.left(cursor.selectionEnd()).toUtf8().size())};
	};
	dialog->set_caret = [this](suble::SearchReplaceEngine::Caret at) {
		const QByteArray text = edit_box_->toPlainText().toUtf8();
		QTextCursor cursor = edit_box_->textCursor();
		cursor.setPosition(QString::fromUtf8(text.left(int(at.start))).size());
		cursor.setPosition(QString::fromUtf8(text.left(int(at.end))).size(), QTextCursor::KeepAnchor);
		edit_box_->setTextCursor(cursor);
	};
	dialog->report = [this](QString const &message) { statusBar()->showMessage(message, 4000); };
	dialog->show();
}

void MainWindow::FindNext() {
	// Aegisub's subtitle/find/next: carry on with the last search, or ask what to look for
	if (!search_.Configured()) {
		ShowSearch(false);
		return;
	}
	const QTextCursor cursor = edit_box_->textCursor();
	const QString text = edit_box_->toPlainText();
	suble::SearchReplaceEngine::Caret at{
	    size_t(text.left(cursor.selectionStart()).toUtf8().size()),
	    size_t(text.left(cursor.selectionEnd()).toUtf8().size())};
	bool found = false;
	try {
		found = search_.FindNext(doc_, at);
	} catch (std::exception const &e) {
		statusBar()->showMessage(QString::fromUtf8(e.what()), 4000);
		return;
	}
	if (!found) {
		statusBar()->showMessage(T("No matches found."), 4000);
		return;
	}
	const QByteArray utf8 = edit_box_->toPlainText().toUtf8();
	QTextCursor put = edit_box_->textCursor();
	put.setPosition(QString::fromUtf8(utf8.left(int(at.start))).size());
	put.setPosition(QString::fromUtf8(utf8.left(int(at.end))).size(), QTextCursor::KeepAnchor);
	edit_box_->setTextCursor(put);
}

void MainWindow::ShowSelectLines() {
	// Modeless, as the Find window is: the lines can be picked at and looked over with it open.
	if (select_dialog_) {
		select_dialog_->show();
		select_dialog_->raise();
		select_dialog_->activateWindow();
		return;
	}
	auto *dialog = new SelectLinesDialog(doc_, this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	select_dialog_ = dialog;
	connect(dialog, &QObject::destroyed, this, [this] { select_dialog_ = nullptr; });
	dialog->show();
}

void MainWindow::ApplyPerspSettings() {
	// visual_tool_perspective.cpp SetSubTool: the buttons are the settings, the lock only means
	// something while the plane is shown, and the \org button carries the mode it is on.
	int settings = 0;
	if (actionByName("visual/persp/plane")->isChecked()) settings |= VisualTools::PerspOuter;
	if (actionByName("visual/persp/lock_outer")->isChecked()) settings |= VisualTools::PerspLockOuter;
	if (actionByName("visual/persp/grid")->isChecked()) settings |= VisualTools::PerspGrid;
	settings |= persp_org_;
	actionByName("visual/persp/lock_outer")->setEnabled((settings & VisualTools::PerspOuter) != 0);

	struct OrgLabel { const char *label; const char *help; };
	const OrgLabel org_labels[] = {
	    {"\\org Mode: Center", "Puts \\org at the center of the perspective quad"},
	    {"\\org Mode: No \\fax",
	     "Finds a value for \\org where \\fax can be zero, if possible. Use this mode if your event "
	     "contains line breaks."},
	    {"\\org Mode: Keep", "Fixes the position of \\org"},
	};
	// and the picture on the button is the one Aegisub gives the mode's own command, so the button
	// says which mode it is on without being read
	static const char *const org_icons[] = {"visual_perspective_orgmode_center",
	                                        "visual_perspective_orgmode_nofax",
	                                        "visual_perspective_orgmode_keep"};
	const int which = (persp_org_ >> 4) % 3;
	const OrgLabel &org = org_labels[which];
	QAction *org_action = actionByName("visual/persp/orgmode");
	org_action->setText(T(org.label));
	org_action->setIcon(suble_qt::Icon(org_icons[which]));
	org_action->setToolTip(T(org.label) + QString(". ") + T("Click to cycle.") + "\n" + T(org.help));

	QSettings settings_file;
	settings_file.setValue("tool/visual/perspective/outer",
	                       (settings & VisualTools::PerspOuter) != 0);
	settings_file.setValue("tool/visual/perspective/outer_locked",
	                       (settings & VisualTools::PerspLockOuter) != 0);
	settings_file.setValue("tool/visual/perspective/grid", (settings & VisualTools::PerspGrid) != 0);
	settings_file.setValue("tool/visual/perspective/org_mode", persp_org_ >> 4);

	tools_.SetPerspSettings(settings);
	RefreshToolMarks();
}

void MainWindow::LoadPerspSettings() {
	QSettings settings;
	auto check = [&](const char *name, const char *key) {
		actionByName(name)->setChecked(settings.value(key, false).toBool());
	};
	check("visual/persp/plane", "tool/visual/perspective/outer");
	check("visual/persp/lock_outer", "tool/visual/perspective/outer_locked");
	check("visual/persp/grid", "tool/visual/perspective/grid");
	persp_org_ = (settings.value("tool/visual/perspective/org_mode", 0).toInt() % 3) << 4;
	ApplyPerspSettings();
}

void MainWindow::ApplyClipMode() {
	for (auto const &entry : kClipModes)
		if (actionByName(entry.name)->isChecked()) { tools_.SetClipMode(entry.mode); break; }
	RefreshToolMarks();
}

void MainWindow::RefreshToolMarks() {
	// the clip and the perspective quad follow the line that is picked now
	tools_.RefreshSpline();
	tools_.RefreshPerspective();
	std::vector<ScreenWidget::ToolMarks> all;
	// what a script unit is on screen right now: the parts Aegisub keeps the same size whatever the
	// zoom (a ring's smallest radius, the grid) are worked out from it
	for (size_t page = 0, pages = doc_.Proj().pages.size(); page < pages; ++page) {
		const double units = ScriptUnits(page);
		if (units > 0) tools_.SetViewScale(screen_->Scale() / units);
		const auto marks = tools_.MarksFor(page);
		if (marks.handles.empty() && !marks.scale_at && marks.shapes.empty() && marks.triangles.empty() &&
		    marks.points.empty() && marks.small_circles.empty())
			continue;
		if (units <= 0) continue;
		ScreenWidget::ToolMarks out;
		out.page = page;
		out.shapes = marks.shapes;
		out.points = marks.points;
		for (auto &point : out.points) point.at /= units;
		for (auto &shape : out.shapes)
			for (QPointF &point : shape.points) point /= units;
		for (QPointF const &point : marks.triangles) out.triangles.push_back(point / units);
		for (QPointF const &point : marks.small_circles) out.small_circles.push_back(point / units);
		out.active_small_circle = marks.active_small_circle;
		for (QPointF const &handle : marks.handles) out.handles.push_back(handle / units);
		out.selected = marks.selected;
		out.active_handle = marks.active_handle;
		if (marks.scale_at) {
			out.scale_at = *marks.scale_at / units;
			out.scale_x = marks.scale_x;
			out.scale_y = marks.scale_y;
		}
		all.push_back(std::move(out));
	}
	screen_->SetToolMarks(std::move(all));
}

int MainWindow::BubbleAt(size_t page, QPointF point) const {
	// the last matching line wins: that is the one drawn on top
	if (page >= doc_.Proj().pages.size()) return -1;
	const double units = suble::ScriptUnitsPerPixel(doc_.Ass(), doc_.Proj().pages[page].width);
	point *= units;   // the boxes are in script coordinates
	int found = -1;
	for (int row = 0, rows = doc_.LineCount(); row < rows; ++row) {
		AssDialogue const *line = doc_.Line(row);
		if (!line || doc_.PageOfLine(row) != page) continue;
		const auto serial = suble::ParseSerial(line->Effect.get());
		if (!serial || serial->kind != suble::SerialKind::Bubble) continue;
		const auto box = suble::ReadBubble(*line);
		if (!box) continue;
		if (point.x() >= box->x && point.x() <= box->x + box->width &&
		    point.y() >= box->y && point.y() <= box->y + box->height)
			found = row;
	}
	return found;
}

suble::Shape const &MainWindow::CurrentShape() const {
	const QString id = QSettings().value("bubble/shape", "rounded").toString();
	if (auto const *shape = suble::FindShape(id.toStdString())) return *shape;
	return suble::Shapes().front();
}

void MainWindow::AddBubble(suble::Shape const &shape, std::optional<std::pair<size_t, QPointF>> where) {
	auto const &pages = doc_.Proj().pages;
	if (pages.empty()) {
		statusBar()->showMessage(T("Add an image first: a bubble goes on a page."), 4000);
		return;
	}
	const size_t page = where ? where->first : std::min(screen_->CurrentPage(), pages.size() - 1);
	// \pos is in the script's own coordinates, not page pixels, so the page is measured in those first
	const suble::ShapeRect sheet =
	    suble::ScriptPage(doc_.Ass(), pages[page].width, pages[page].height);
	suble::BubbleBox box = suble::DefaultBubbleBox(int(std::lround(sheet.width)),
	                                               int(std::lround(sheet.height)), &shape);
	if (where) {
		// the bubble lands around the point that was clicked, kept inside the page
		const double units = suble::ScriptUnitsPerPixel(doc_.Ass(), pages[page].width);
		box.x = std::clamp(where->second.x() * units - box.width / 2, 0.0,
		                   std::max(0.0, sheet.width - box.width));
		box.y = std::clamp(where->second.y() * units - box.height / 2, 0.0,
		                   std::max(0.0, sheet.height - box.height));
	}
	const int row = suble::AddBubble(doc_, shape, page, box);
	if (row >= 0) edit_box_->setFocus();
}

void MainWindow::AddTextForBubble(int row) {
	if (row < 0) row = doc_.ActiveRow();
	if (row < 0) return;
	if (suble::AddTextForBubble(doc_, row) < 0) {
		statusBar()->showMessage(T("Select a bubble first."), 4000);
		return;
	}
	// the caret goes after the tags the new line carries, so typing lands in the bubble
	edit_box_->setFocus();
	QTextCursor cursor = edit_box_->textCursor();
	cursor.movePosition(QTextCursor::End);
	edit_box_->setTextCursor(cursor);
}

void MainWindow::RenumberBubbles() {
	const int bubbles = suble::Renumber(doc_.Edit());
	doc_.Commit("renumber bubbles", suble::DocumentChange::Kind::LineText);
	statusBar()->showMessage(T("Renumbered"), 4000);
	(void)bubbles;
}

std::vector<suble::LineWarning> MainWindow::Warnings() const {
	if (!fit_check_) fit_check_ = std::make_unique<suble::FitCheck>(doc_.ScriptText());
	return suble::CheckLines(doc_, fit_check_.get());
}

void MainWindow::RefreshWarnings() {
	if (!model_) return;
	std::map<int, QString> reasons;
	for (auto const &warning : Warnings())
		reasons[warning.row] = WarningsDialog::ReasonsText(warning, "\n");
	model_->SetWarnings(std::move(reasons));
}

bool MainWindow::WarnAbout(WarningsDialog::Moment moment) {
	const auto warnings = Warnings();
	// Only the tags that have nothing to animate over open the dialog. The other warnings — a bubble
	// whose text line is still to come, a line that would not fit — are the grid's marks and the
	// status bar's business, so an ordinary half-finished page does not stop every save. What the
	// dialog lists once it is open is still everything that is wrong (requirements section 11).
	const bool tags = std::any_of(warnings.begin(), warnings.end(),
	                              [](suble::LineWarning const &warning) { return !warning.tags.empty(); });
	if (!tags) return true;
	if (ask_warnings) return ask_warnings(moment, warnings);

	WarningsDialog dialog(warnings, moment, this);
	dialog.OnGoToLine([this](int row) {
		doc_.SetSelection({row}, row);
		ShowLine(row);
	});
	const bool carry_on = dialog.exec() == QDialog::Accepted;
	if (dialog.RemoveTags()) {
		std::vector<int> rows;
		for (auto const &warning : warnings)
			if (!warning.tags.empty()) rows.push_back(warning.row);
		const int changed = suble::RemoveAnimatedTags(doc_, rows, "remove animated tags");
		statusBar()->showMessage(changed == 1 ? T("Tags removed from one line")
		                                      : T("Tags removed from %1 lines").arg(changed), 4000);
	}
	return carry_on;
}

void MainWindow::FitText(bool all) {
	std::vector<int> rows;
	if (all) rows = suble::TextLineRows(doc_);
	else
		for (int row : doc_.Selection()) {
			AssDialogue const *line = doc_.Line(row);
			const auto serial = line ? suble::ParseSerial(line->Effect.get())
			                         : std::optional<suble::Serial>();
			if (serial && serial->kind == suble::SerialKind::Text) rows.push_back(row);
		}
	if (rows.empty()) {
		statusBar()->showMessage(all ? T("There is no bubble text to fit.")
		                             : T("Select a bubble's text line first."), 4000);
		return;
	}

	suble::FitOptions options;
	options.min_font_size = QSettings().value("fit/min_size", OptionsDialog::kDefaultFitMinSize).toDouble();

	std::vector<int> too_small;
	// a whole project takes a few milliseconds a line: the cursor says so while it runs
	QApplication::setOverrideCursor(Qt::WaitCursor);
	const int fitted = suble::FitTextLines(doc_, rows, options,
	                                       all ? "fit all text" : "fit text", &too_small);
	QApplication::restoreOverrideCursor();
	if (!too_small.empty()) {
		const int smallest = int(options.min_font_size);
		statusBar()->showMessage(too_small.size() == 1
			? T("Line %1 does not fit its bubble above the minimum font size of %2.")
			      .arg(too_small.front() + 1).arg(smallest)
			: T("%1 lines do not fit their bubbles above the minimum font size of %2.")
			      .arg(int(too_small.size())).arg(smallest),
			8000);
	}
	else if (fitted == 0) statusBar()->showMessage(T("Nothing to change: the text already fits."), 4000);
	else statusBar()->showMessage(fitted == 1 ? T("Text fitted") : T("%1 lines fitted").arg(fitted), 4000);
	RefreshWarnings();
	WarnAbout(WarningsDialog::Moment::Review);
}

void MainWindow::SetShowBubbleNumbers(bool on) {
	show_bubble_numbers_ = on;
	QSettings().setValue("bubble/show_numbers", on);
	const bool guard = syncing_;
	syncing_ = true;
	numbers_box_->setChecked(on);
	actionByName("bubble/numbers")->setChecked(on);
	syncing_ = guard;
	RefreshBubbleMarks();
}

void MainWindow::SetLinkedMove(bool on) {
	linked_move_ = on;
	tools_.linked_move = on;
	QSettings().setValue("bubble/linked_move", on);
	const bool guard = syncing_;
	syncing_ = true;
	linked_move_box_->setChecked(on);
	actionByName("bubble/linked_move")->setChecked(on);
	syncing_ = guard;
}

void MainWindow::RefreshBubbleMarks() {
	std::vector<ScreenWidget::BubbleMark> marks;
	if (show_bubble_numbers_) {
		for (int row = 0, rows = doc_.LineCount(); row < rows; ++row) {
			AssDialogue const *line = doc_.Line(row);
			if (!line) continue;
			const auto serial = suble::ParseSerial(line->Effect.get());
			if (!serial || serial->kind != suble::SerialKind::Bubble) continue;
			const auto box = suble::ReadBubble(*line);
			const auto page = doc_.PageOfLine(row);
			if (!box || !page || *page >= doc_.Proj().pages.size()) continue;
			// back from script coordinates into page pixels, which is what the screen draws in
			const double units = suble::ScriptUnitsPerPixel(doc_.Ass(), doc_.Proj().pages[*page].width);
			if (units <= 0) continue;
			marks.push_back({*page, QPointF(box->x / units, box->y / units), serial->number});
		}
	}
	screen_->SetBubbleMarks(std::move(marks));
	RefreshToolMarks();   // the tools' own marks follow the same lines
}

std::pair<int, int> MainWindow::EditBoxSelection() const {
	const QString text = edit_box_->toPlainText();
	const QTextCursor cursor = edit_box_->textCursor();
	return {int(text.left(cursor.selectionStart()).toUtf8().size()),
	        int(text.left(cursor.selectionEnd()).toUtf8().size())};
}

void MainWindow::SetEditBoxSelection(int start, int end) {
	const QByteArray text = edit_box_->toPlainText().toUtf8();
	auto index = [&](int bytes) {
		return QString::fromUtf8(text.left(std::clamp(bytes, 0, int(text.size())))).size();
	};
	QTextCursor cursor = edit_box_->textCursor();
	cursor.setPosition(index(start));
	if (end != start) cursor.setPosition(index(end), QTextCursor::KeepAnchor);
	edit_box_->setTextCursor(cursor);
}

void MainWindow::PickTagColour(int which) {
	static agi::Color AssStyle::*const kFields[4] = {&AssStyle::primary, &AssStyle::secondary,
	                                                 &AssStyle::outline, &AssStyle::shadow};
	static const char *const kTags[4] = {"\\c", "\\2c", "\\3c", "\\4c"};
	static const char *const kAlternatives[4] = {"\\1c", "", "", ""};
	static const char *const kAlphas[4] = {"\\1a", "\\2a", "\\3a", "\\4a"};

	const int active_row = doc_.ActiveRow();
	AssDialogue *active_line = active_row >= 0 ? doc_.Line(active_row) : nullptr;
	if (!active_line) return;

	// Aegisub show_color_picker: the colour at the cursor on every selected line, the active one shown
	const auto selection = EditBoxSelection();
	const int sel_start = selection.first, sel_end = selection.second;
	const int norm_sel_start = suble::NormalizePos(active_line->Text, sel_start);

	std::vector<int> rows = doc_.Selection();
	if (rows.empty()) rows.push_back(active_row);

	struct LineColour {
		int row;
		agi::Color colour;   ///< what it is now, so a changed alpha is noticed
		int shift = 0;       ///< how far this line's text has moved since the picker opened
	};
	auto lines = std::make_shared<std::vector<LineColour>>();
	agi::Color initial;
	for (int row : rows) {
		AssDialogue *line = doc_.Line(row);
		if (!line) continue;
		agi::Color colour = suble::StyleOfLine(doc_, line).*kFields[which];
		suble::ParsedLine parsed(line);
		const int blockn = parsed.BlockAtPos(norm_sel_start);
		const int alpha = parsed.GetInt(blockn, int(colour.a), kAlphas[which], "\\alpha");
		colour = parsed.GetColor(blockn, colour, kTags[which], kAlternatives[which]);
		colour.a = static_cast<unsigned char>(alpha);
		if (line == active_line) initial = colour;
		lines->push_back({row, colour});
	}

	auto *picker = new ColorPickerDialog(initial, true, this);
	picker->setAttribute(Qt::WA_DeleteOnClose);
	auto applied = std::make_shared<bool>(false);
	picker->on_change = [this, which, lines, applied, sel_start, norm_sel_start](agi::Color chosen) {
		int active_shift = 0;
		const int active_row = doc_.ActiveRow();
		doc_.Edit();
		std::vector<int> touched;
		for (auto &entry : *lines) {
			AssDialogue *line = doc_.Line(entry.row);
			if (!line) continue;
			suble::ParsedLine parsed(line);
			int shift = parsed.SetTag(kTags[which], chosen.GetAssOverrideFormatted(), norm_sel_start,
			                          sel_start + entry.shift);
			if (chosen.a != entry.colour.a) {
				shift += parsed.SetTag(kAlphas[which], agi::format("&H%02X&", int(chosen.a)), norm_sel_start,
				                       sel_start + entry.shift + shift);
				entry.colour.a = chosen.a;
			}
			entry.shift += shift;
			if (entry.row == active_row) active_shift = entry.shift;
			touched.push_back(entry.row);
		}
		*applied = true;
		doc_.Commit("set color", suble::DocumentChange::Kind::LineText, touched, "set color");
		if (active_shift) SetEditBoxSelection(sel_start + active_shift, sel_start + active_shift);
	};
	picker->on_finished = [this, applied, sel_start, sel_end](bool ok, agi::Color) {
		if (!ok && *applied) {
			doc_.Undo();
			SetEditBoxSelection(sel_start, sel_end);
		}
	};
	picker->show();
}

void MainWindow::PickTagFont() {
	const int active_row = doc_.ActiveRow();
	AssDialogue *active_line = active_row >= 0 ? doc_.Line(active_row) : nullptr;
	if (!active_line) return;

	const auto selection = EditBoxSelection();
	const int sel_start = selection.first, sel_end = selection.second;
	const int insertion_point = suble::NormalizePos(active_line->Text, sel_start);

	// Aegisub edit/font: the font a line shows at the cursor, from its style and the tags before it
	auto font_for_line = [&](suble::ParsedLine const &parsed) {
		const int blockn = parsed.BlockAtPos(insertion_point);
		const AssStyle style = suble::StyleOfLine(doc_, parsed.line);
		QFont font(QString::fromStdString(parsed.GetString(blockn, style.font, "\\fn")));
		font.setPointSize(parsed.GetInt(blockn, int(style.fontsize), "\\fs"));
		font.setItalic(parsed.GetBool(blockn, style.italic, "\\i"));
		font.setBold(parsed.GetBool(blockn, style.bold, "\\b"));
		font.setUnderline(parsed.GetBool(blockn, style.underline, "\\u"));
		return font;
	};

	const QFont initial = font_for_line(suble::ParsedLine(active_line));
	bool ok = false;
	const QFont font = QFontDialog::getFont(&ok, initial, this, T("Select Font"));
	if (!ok || font == initial) return;

	const int shift = suble::UpdateLines(doc_, "set font", sel_start, sel_end,
	                                     [&](AssDialogue *line, int start, int, int norm_start, int) {
		suble::ParsedLine parsed(line);
		const QFont before = font_for_line(parsed);
		int moved = 0;
		auto set_tag = [&](const char *tag, std::string const &value) {
			moved += parsed.SetTag(tag, value, norm_start, start + moved);
		};
		if (font.family() != before.family()) set_tag("\\fn", font.family().toStdString());
		if (font.pointSize() != before.pointSize()) set_tag("\\fs", std::to_string(font.pointSize()));
		if (font.bold() != before.bold()) set_tag("\\b", std::to_string(font.bold()));
		if (font.italic() != before.italic()) set_tag("\\i", std::to_string(font.italic()));
		if (font.underline() != before.underline()) set_tag("\\u", std::to_string(font.underline()));
		return moved;
	});
	SetEditBoxSelection(sel_start + shift, sel_end + shift);
}

void MainWindow::SetShowOriginal(bool on) {
	// Aegisub DoOnSplit: the box above the text and the buttons below it come and go together
	edit_bar_->ShowOriginalRow(on);
	original_box_->setVisible(on);
	QSettings().setValue("subtitle/show_original", on);
	if (on) LoadEditBox();
}

void MainWindow::EditLineStyle() {
	AssDialogue *line = doc_.ActiveRow() >= 0 ? doc_.Line(doc_.ActiveRow()) : nullptr;
	if (!line) return;
	AssStyle *style = const_cast<AssFile &>(doc_.Ass()).GetStyle(line->Style);
	if (!style) return;
	// Aegisub opens this one modally (DialogStyleEditor::ShowModal); Suble's dialogs are modeless and
	// raise the one already open instead, as the spell checker and the Styles Manager do.
	if (auto *open = dynamic_cast<StyleEditorDialog *>(line_style_editor_.data())) {
		open->raise();
		open->activateWindow();
		return;
	}
	// the edit goes through the same core call as the Styles Manager's editor, which rewrites the
	// style's own script line (ApplyStyle calls UpdateData) so the pages re-render
	auto *editor = new StyleEditorDialog(*style, QFontDatabase::families(), this);
	editor->setAttribute(Qt::WA_DeleteOnClose);
	line_style_editor_ = editor;
	auto name = std::make_shared<std::string>(style->name);
	editor->on_apply = [this, name, editor](AssStyle const &edited) {
		if (AssStyle *same = const_cast<AssFile &>(doc_.Ass()).GetStyle(edited.name))
			if (QString::compare(QString::fromStdString(same->name), QString::fromStdString(*name),
			                     Qt::CaseInsensitive) != 0) {
				QMessageBox::warning(editor, T("Style name conflict"),
				                     T("There is already a style with this name. Please choose another name."));
				return false;
			}
		bool rename_usage = false;
		if (*name != edited.name && suble::StyleIsUsed(doc_, *name)) {
			const int answer = QMessageBox::question(editor, T("Update script?"),
				T("Do you want to change all instances of this style in the script to this new name?"),
				QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
			if (answer == QMessageBox::Cancel) return false;
			rename_usage = answer == QMessageBox::Yes;
		}
		if (suble::ApplyStyle(doc_, *name, edited, rename_usage) != suble::StyleApply::Ok) return false;
		*name = edited.name;   // a further Apply edits the same style again
		return true;
	};
	editor->show();
}

void MainWindow::LoadEditBox() {
	// While a visual tool drags, the active line's text is reloaded and highlighted on every step,
	// which the drag does not need; the release reloads it once.
	if (tools_.Dragging()) return;

	const bool guard = syncing_;
	syncing_ = true;
	int row = doc_.ActiveRow();
	AssDialogue *line = row >= 0 ? doc_.Line(row) : nullptr;
	edit_box_->setEnabled(line != nullptr);
	QString text = line ? QString::fromStdString(line->Text.get()) : QString();
	// Aegisub colours a karaoke template line (a comment whose effect starts with "template") its own way
	edit_box_->SetKaraokeTemplate(line && line->Comment &&
	                              QString::fromStdString(line->Effect.get()).startsWith("template",
	                                                                                    Qt::CaseInsensitive));
	if (edit_box_->toPlainText() != text) edit_box_->setPlainText(text);

	// the controls above the box: the line's own fields, and what the script offers to choose from
	QStringList styles, actors, effects;
	for (auto const &style : doc_.Ass().Styles) styles << QString::fromStdString(style.name);
	for (int i = 0, rows = doc_.LineCount(); i < rows; ++i) {
		AssDialogue *other = doc_.Line(i);
		if (!other) continue;
		const QString actor = QString::fromStdString(other->Actor.get());
		const QString effect = QString::fromStdString(other->Effect.get());
		if (!actor.isEmpty() && !actors.contains(actor)) actors << actor;
		if (!effect.isEmpty() && !effects.contains(effect)) effects << effect;
	}
	actors.sort();
	effects.sort();
	edit_bar_->SetChoices(styles, actors, effects);

	EditBar::Fields fields;
	if (line) {
		fields.comment = line->Comment;
		fields.style = QString::fromStdString(line->Style.get());
		fields.actor = QString::fromStdString(line->Actor.get());
		fields.effect = QString::fromStdString(line->Effect.get());
		fields.layer = line->Layer;
		for (int i = 0; i < 3; ++i) fields.margin[i] = line->Margin[i];
	}
	edit_bar_->ShowFields(fields, line != nullptr);
	const AssStyle style = suble::StyleOfLine(doc_, line);
	const agi::Color colours[4] = {style.primary, style.secondary, style.outline, style.shadow};
	edit_bar_->SetColours(colours);

	// Aegisub's InitialLineState: the text the line had when it was picked, kept for Show Original
	if (line) {
		if (line->Id != initial_line_id_) {
			initial_line_id_ = line->Id;
			initial_text_ = line->Text;
		}
	}
	else {
		initial_line_id_ = 0;
		initial_text_.clear();
	}
	if (edit_bar_->showOriginalBox()->isChecked()) {   // as Aegisub asks its own split box
		const QString initial = QString::fromStdString(initial_text_);
		if (original_box_->toPlainText() != initial) original_box_->setPlainText(initial);
	}
	syncing_ = guard;
}

void MainWindow::UpdateUi() {
	QString name = path_.isEmpty() ? T("Untitled") : QFileInfo(path_).fileName();
	setWindowTitle(name + "[*] - Suble");
	setWindowModified(doc_.IsModified());
	UpdateDetachedTitle();
	auto set = [this](const char *action, bool enabled, QString const &text) {
		QAction *a = actionByName(action);
		a->setEnabled(enabled);
		a->setText(text);
	};
	QString u = QString::fromStdString(doc_.UndoDescription());
	QString r = QString::fromStdString(doc_.RedoDescription());
	set("edit/undo", doc_.CanUndo(), u.isEmpty() ? T("&Undo") : T("&Undo") + " " + u);
	set("edit/redo", doc_.CanRedo(), r.isEmpty() ? T("&Redo") : T("&Redo") + " " + r);
	// Aegisub's subtitle/save is validated by IsModified(), so it is there to be used only while there
	// is something to save: its toolbar button greys out after a save (toolbar.cpp OnIdle EnableTool),
	// its menu entry with it, and its hotkey does nothing (cmd::call asks Validate first).
	actionByName("subtitle/save")->setEnabled(doc_.IsModified());
	const bool has_selection = !doc_.Selection().empty();
	actionByName("edit/line/delete")->setEnabled(has_selection);
	// Aegisub validators: copy/cut/duplicate need a selection, join two or more, swap exactly two, paste text on the clipboard
	const bool clip = !QGuiApplication::clipboard()->text().isEmpty();
	actionByName("edit/line/copy")->setEnabled(has_selection);
	actionByName("edit/line/cut")->setEnabled(has_selection);
	actionByName("edit/line/duplicate")->setEnabled(has_selection);
	actionByName("edit/line/join/concatenate")->setEnabled(doc_.Selection().size() > 1);
	actionByName("grid/swap")->setEnabled(doc_.Selection().size() == 2);
	actionByName("edit/line/paste")->setEnabled(clip);
	actionByName("edit/line/paste/over")->setEnabled(clip && has_selection);
	UpdateLineControls();
	{
		QSignalBlocker b1(actionByName("image/mode/link")), b2(actionByName("image/mode/embed"));
		actionByName("image/mode/link")->setChecked(doc_.LinkImages());
		actionByName("image/mode/embed")->setChecked(!doc_.LinkImages());
	}
	QString message = T("%1 lines").replace("%1", QString::number(doc_.LineCount()));
	if (missing_images_ > 0) message += "  -  " + T("%1 linked image(s) not found").replace("%1", QString::number(missing_images_));
	statusBar()->showMessage(message);
}

// ---- Files ----

bool MainWindow::NewDocument() {
	if (!ConfirmDiscard()) return false;
	path_.clear();
	opened_from_.clear();
	doc_.NewEmpty();
	local_scripts_->Reload();
	RefreshPages();
	UpdateUi();
	return true;
}

QDialog *MainWindow::SpellCheck() {
#ifdef SUBLE_HUNSPELL
	if (spellcheck_ && spellcheck_->isVisible()) {
		spellcheck_->raise();
		spellcheck_->activateWindow();
		return spellcheck_;
	}
	auto *dialog = new SpellcheckDialog(doc_, this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	if (!dialog->HasDictionary()) {
		// Aegisub says so and shows nothing
		QMessageBox::warning(this, T("Error"), T("No spellchecker dictionaries available."));
		delete dialog;
		return nullptr;
	}
	// Aegisub closes again when nothing is misspelled; Suble leaves the dialog open, and it says so
	dialog->FindNext();
	spellcheck_ = dialog;
	dialog->show();
	return dialog;
#else
	QMessageBox::warning(this, T("Error"), T("No spellchecker available."));
	return nullptr;
#endif
}

void MainWindow::StartAutosave() {
	// Aegisub writes a copy every so often while the script has unsaved changes
	autosave_timer_ = new QTimer(this);
	connect(autosave_timer_, &QTimer::timeout, this, [this] { Autosave(); });
	ApplyAutosaveInterval();
}

void MainWindow::ApplyAutosaveInterval() {
	if (!autosave_timer_) return;
	const int seconds = suble_qt::Autosave::Seconds();
	if (seconds > 0) autosave_timer_->start(seconds * 1000);
	else autosave_timer_->stop();
}

QString MainWindow::Autosave() {
	if (!doc_.IsModified()) return {};
	std::string error;
	auto bytes = doc_.SaveProject(error);
	if (!bytes) return {};
	QDir().mkpath(suble_qt::Autosave::Directory());
	QString name = path_.isEmpty() ? T("Untitled") : QFileInfo(path_).completeBaseName();
	const QString path = suble_qt::Autosave::PathFor(name, QDateTime::currentDateTime());
	QFile file(path);
	if (!file.open(QIODevice::WriteOnly)) return {};
	file.write(bytes->data(), static_cast<qint64>(bytes->size()));
	file.close();
	statusBar()->showMessage(T("File backup saved as \"%1\".").arg(path), 10000);
	return path;
}

void MainWindow::OpenAutosaved() {
	if (!ConfirmDiscard()) return;
	AutosaveDialog dialog(this);
	if (dialog.exec() != QDialog::Accepted) return;
	const QString path = dialog.ChosenFile();
	if (path.isEmpty()) return;
	QString error;
	if (!OpenFile(path, &error)) {
		QMessageBox::warning(this, T("Suble"), T("Could not open the file:") + "\n" + error);
		return;
	}
	// Aegisub opens the copy but does not let Save overwrite the original file
	path_.clear();
	UpdateUi();
}

void MainWindow::OpenWithCharset() {
	// Aegisub asks for the file first and then for the charset
	if (!ConfirmDiscard()) return;
	const QString path = QFileDialog::getOpenFileName(this, T("Open Subtitles File"), QString(),
		T("Suble projects and ASS scripts (*.suble *.ass *.ssa);;All files (*)"));
	if (path.isEmpty()) return;
	QStringList encodings;
	for (auto const &name : suble::Encodings()) encodings << QString::fromStdString(name);
	bool ok = false;
	const QString charset = QInputDialog::getItem(this, T("Charset"), T("Choose charset code:"),
	                                              encodings, 0, false, &ok);
	if (!ok || charset.isEmpty()) return;
	QString error;
	if (!OpenFile(path, &error, charset))
		QMessageBox::warning(this, T("Suble"), T("Could not open the file:") + "\n" + error);
}

bool MainWindow::OpenFile(QString const &path, QString *error, QString const &charset) {
	auto fail = [&](QString const &why) { if (error) *error = why; return false; };
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly)) return fail(file.errorString());
	QByteArray bytes = file.readAll();
	std::string data(bytes.constData(), static_cast<size_t>(bytes.size()));
	std::string err;
	if (!charset.isEmpty()) {
		std::string converted;
		if (!suble::ToUtf8(data, charset.toStdString(), converted, err)) return fail(QString::fromStdString(err));
		data = std::move(converted);
	}
	const bool project = path.endsWith(suble::kProjectExtension, Qt::CaseInsensitive);
	if (!(project ? doc_.OpenProject(data, err) : doc_.OpenScript(data, err)))
		return fail(QString::fromStdString(err));
	// An imported ASS script has no project yet, so Save asks for a .suble name.
	path_ = project ? path : QString();
	opened_from_ = path;
	RecentAdd("Subtitle", path);
	if (project) BackupOnOpen(path);
	DecideLoadLinked();
	doc_.SetSelection(doc_.LineCount() > 0 ? std::vector<int>{0} : std::vector<int>{}, 0);
	RefreshPages();
	ApplyDefaultZoom();   // a newly opened project starts at the default zoom (or fitted if wider)
	FollowSelection();
	UpdateUi();
	local_scripts_->Reload();   // Aegisub's LocalScriptManager listens for a file being opened
	return true;
}

bool MainWindow::SaveFile(QString const &path, QString *error) {
	auto fail = [&](QString const &why) { if (error) *error = why; return false; };
	std::string err;
	auto bytes = doc_.SaveProject(err);
	if (!bytes) return fail(QString::fromStdString(err));
	QSaveFile file(path);
	if (!file.open(QIODevice::WriteOnly)) return fail(file.errorString());
	file.write(bytes->data(), static_cast<qint64>(bytes->size()));
	if (!file.commit()) return fail(file.errorString());
	path_ = path;
	RecentAdd("Subtitle", path);
	UpdateUi();
	return true;
}

void MainWindow::SetLoadsLinkedImages(bool on) {
	if (load_linked_images_ == on) return;
	load_linked_images_ = on;
	image_cache_.clear();
	last_sources_.clear();   // the page list is the same; the images behind it are not
	RefreshPages();
	UpdateUi();
}

void MainWindow::DecideLoadLinked() {
	// Aegisub option "App/Auto/Load Linked Files": 0 never, 1 always, 2 ask.
	int linked = 0;
	for (auto const &page : doc_.Proj().pages) if (!page.embedded) ++linked;
	if (linked == 0) {
		load_linked_images_ = true;
		return;
	}
	const int mode = QSettings().value("app/load_linked_files", OptionsDialog::kDefaultLoadLinked).toInt();
	if (mode == 0) { load_linked_images_ = false; return; }
	if (mode != 2) { load_linked_images_ = true; return; }
	if (ask_load_linked) { load_linked_images_ = ask_load_linked(linked); return; }
	load_linked_images_ = QMessageBox::question(this, T("Suble"),
		T("This project links %1 image file(s). Read them now?").arg(linked)) == QMessageBox::Yes;
}

void MainWindow::BackupOnOpen(QString const &path) {
	// Aegisub subs_controller.cpp: on open, the file as it was is copied to the Automatic Backup folder.
	if (!QSettings().value("autosave/backup", OptionsDialog::kDefaultBackupOn).toBool()) return;
	if (path.isEmpty() || !QFileInfo::exists(path)) return;
	QString option = QSettings().value("path/backup",
	                                   QString::fromLatin1(OptionsDialog::kDefaultBackupPath)).toString().trimmed();
	// An empty path means the folder of the file itself, as in Aegisub.
	QString folder = option.isEmpty() ? QFileInfo(path).absolutePath() : paths::DecodeString(option);
	if (folder.isEmpty()) return;
	QDir().mkpath(folder);
	QFileInfo info(path);
	const QString copy = QDir(folder).filePath(info.completeBaseName() + ".ORIGINAL." + info.suffix());
	QFile::remove(copy);
	QFile::copy(path, copy);
}

bool MainWindow::ExportFile(QString const &path, suble::ExportFormat format, std::vector<std::string> const &filters,
                            std::string const &encoding, QString *error) {
	auto fail = [&](QString const &why) { if (error) *error = why; return false; };
	std::string bytes, err;
	if (!suble::ExportBytes(doc_, format, filters, encoding, bytes, err)) return fail(QString::fromStdString(err));
	QSaveFile file(path);
	if (!file.open(QIODevice::WriteOnly)) return fail(file.errorString());
	file.write(bytes.data(), static_cast<qint64>(bytes.size()));
	if (!file.commit()) return fail(file.errorString());
	return true;
}

void MainWindow::ExportDialogRun() {
	if (!WarnAbout(WarningsDialog::Moment::Export)) return;
	QSettings settings;
	const auto saved = settings.value("export/format", 0).toInt() == 1 ? suble::ExportFormat::Txt : suble::ExportFormat::Ass;
	auto const &props = doc_.Ass().Properties;
	ExportDialog dialog(props.export_filters, props.export_encoding, saved, this);
	const bool accepted = dialog.exec() == QDialog::Accepted;
	// Like Aegisub the choices are kept in the script (Export Filters / Export Encoding) even when cancelled
	// for the filters; the encoding only when exporting. They are stored without an undo step.
	settings.setValue("export/format", dialog.Format() == suble::ExportFormat::Txt ? 1 : 0);
	doc_.Edit().Properties.export_filters = dialog.SelectedFiltersText();
	if (!accepted) return;
	doc_.Edit().Properties.export_encoding = dialog.Encoding();

	const bool txt = dialog.Format() == suble::ExportFormat::Txt;
	QString start = path_.isEmpty() ? QString() : QFileInfo(path_).completeBaseName() + (txt ? ".txt" : ".ass");
	QString path = QFileDialog::getSaveFileName(this, T("Export Subtitles File"), start,
	                                            txt ? T("Plain text (*.txt)") : T("Advanced SubStation Alpha (*.ass)"));
	if (path.isEmpty()) return;
	const char *ext = txt ? ".txt" : ".ass";
	if (!path.endsWith(ext, Qt::CaseInsensitive)) path += ext;
	QString err;
	if (!ExportFile(path, dialog.Format(), dialog.SelectedFilters(), dialog.Encoding(), &err))
		QMessageBox::warning(this, T("Error exporting subtitles"), err);
}

bool MainWindow::ConfirmDiscard() {
	if (!doc_.IsModified()) return true;
	// Same wording and buttons as Aegisub's "Unsaved changes" dialog.
	QString name = path_.isEmpty() ? T("Untitled") : QDir::toNativeSeparators(path_);
	QMessageBox box(QMessageBox::Question, T("Unsaved changes"),
	                T("Do you want to save changes to %1?").arg(name),
	                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, this);
	box.setDefaultButton(QMessageBox::Yes);
	box.setEscapeButton(QMessageBox::Cancel);
	auto answer = box.exec();
	if (answer == QMessageBox::Cancel) return false;
	if (answer == QMessageBox::No) return true;   // discard
	SaveDialog(false);
	return !doc_.IsModified();                    // false if the save was cancelled or failed
}

QString MainWindow::NewEntryName(QString const &safe_name, std::vector<suble::ZipEntry> const &pending, size_t &counter) const {
	QString entry;
	auto taken = [&](QString const &e) {
		const std::string name = e.toStdString();
		if (doc_.Proj().FindFile(name)) return true;
		return std::any_of(pending.begin(), pending.end(), [&](suble::ZipEntry const &f) { return f.name == name; });
	};
	do entry = QString("pages/%1-%2").arg(++counter, 3, 10, QChar('0')).arg(safe_name);
	while (taken(entry));
	return entry;
}

static QString SafeName(QString const &name) {
	QString safe = name;
	for (QChar &c : safe) if (!(c.isLetterOrNumber() && c.unicode() < 128) && c != '.' && c != '-' && c != '_') c = '_';
	return safe;
}

bool MainWindow::OpenImages(QStringList const &paths, QString *error) {
	QStringList sorted = paths;
	QCollator collator;
	collator.setNumericMode(true);
	collator.setCaseSensitivity(Qt::CaseInsensitive);
	std::sort(sorted.begin(), sorted.end(), [&](QString const &a, QString const &b) {
		return collator.compare(QFileInfo(a).fileName(), QFileInfo(b).fileName()) < 0;
	});
	const bool link = doc_.LinkImages();
	std::vector<suble::PageInfo> pages;
	std::vector<suble::ZipEntry> files;
	size_t counter = doc_.Proj().files.size();
	for (QString const &path : sorted) {
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly)) {
			if (error) *error = path + ": " + file.errorString();
			return false;
		}
		QByteArray bytes = file.readAll();
		QImage img = QImage::fromData(bytes);
		if (img.isNull()) {
			if (error) *error = path + ": " + T("not an image Suble can read");
			return false;
		}
		QString name = QFileInfo(path).fileName();
		suble::PageInfo info;
		info.name = name.toStdString();
		info.width = img.width();
		info.height = img.height();
		if (link) {
			info.embedded = false;
			info.source = QFileInfo(path).absoluteFilePath().toStdString();
		}
		else {
			QString entry = NewEntryName(SafeName(name), files, counter);
			info.embedded = true;
			info.source = entry.toStdString();
			files.push_back({entry.toStdString(), std::string(bytes.constData(), size_t(bytes.size()))});
		}
		pages.push_back(info);
	}
	load_linked_images_ = true;   // the person just picked these files
	doc_.AddPages(std::move(pages), std::move(files));
	for (QString const &path : sorted) RecentAdd("Images", path);
	return true;
}

bool MainWindow::AddImagesAsking(QStringList const &paths, QString *error) {
	if (paths.isEmpty()) return true;
	if (doc_.Proj().pages.empty()) {
		std::optional<bool> link;
		if (ask_image_mode) link = ask_image_mode();
		else {
			QMessageBox box(QMessageBox::Question, T("Image connection"),
			                T("Do you want to embed the image(s) in the project file, or only link them?"),
			                QMessageBox::NoButton, this);
			auto *embed = box.addButton(T("Embed"), QMessageBox::AcceptRole);
			auto *linkb = box.addButton(T("Link"), QMessageBox::AcceptRole);
			box.addButton(QMessageBox::Cancel);
			box.setDefaultButton(embed);
			box.exec();
			QAbstractButton *clicked = box.clickedButton();
			if (clicked == static_cast<QAbstractButton *>(embed)) link = false;
			else if (clicked == static_cast<QAbstractButton *>(linkb)) link = true;
		}
		if (!link) return false;   // cancelled
		doc_.SetImageMode(*link);
	}
	return OpenImages(paths, error);
}

bool MainWindow::SetImageMode(bool link, QString const &folder, QString *error) {
	auto fail = [&](QString const &why) { if (error) *error = why; return false; };
	if (link == doc_.LinkImages()) return true;
	auto const &pages = doc_.Proj().pages;
	if (pages.empty()) {
		doc_.SetImageMode(link);
		UpdateUi();
		return true;
	}
	std::vector<suble::PageInfo> infos = pages;
	std::vector<suble::ZipEntry> files;
	if (link) {
		// Write the embedded images into the folder and link to them.
		QDir dir(folder);
		if (folder.isEmpty() || !dir.exists()) return fail(T("The folder does not exist."));
		for (size_t i = 0; i < infos.size(); ++i) {
			auto const *file = doc_.FindPageFile(i);
			if (!file) return fail(QString::fromStdString(infos[i].name) + ": " + T("the image is not in the project"));
			QString base = QFileInfo(QString::fromStdString(infos[i].name)).completeBaseName();
			QString suffix = QFileInfo(QString::fromStdString(infos[i].name)).suffix();
			QString target;
			for (int n = 0;; ++n) {
				QString name = base + (n ? QString(" (%1)").arg(n) : QString()) + (suffix.isEmpty() ? QString() : "." + suffix);
				target = dir.absoluteFilePath(name);
				QFile existing(target);
				if (!existing.exists()) break;
				// Reuse an identical file that is already there.
				if (existing.open(QIODevice::ReadOnly) && existing.readAll() == QByteArray::fromRawData(file->data.data(), int(file->data.size()))) break;
			}
			QFile out(target);
			if (!out.exists()) {
				if (!out.open(QIODevice::WriteOnly) || out.write(file->data.data(), qint64(file->data.size())) != qint64(file->data.size()))
					return fail(target + ": " + out.errorString());
			}
			infos[i].embedded = false;
			infos[i].source = target.toStdString();
		}
	}
	else {
		// Read the linked files into the project.
		size_t counter = doc_.Proj().files.size();
		for (auto &info : infos) {
			QFile file(QString::fromStdString(info.source));
			if (!file.open(QIODevice::ReadOnly)) return fail(QString::fromStdString(info.source) + ": " + file.errorString());
			QByteArray bytes = file.readAll();
			QImage img = QImage::fromData(bytes);
			if (img.isNull()) return fail(QString::fromStdString(info.source) + ": " + T("not an image Suble can read"));
			QString entry = NewEntryName(SafeName(QString::fromStdString(info.name)), files, counter);
			info.embedded = true;
			info.source = entry.toStdString();
			info.width = img.width();
			info.height = img.height();
			files.push_back({entry.toStdString(), std::string(bytes.constData(), size_t(bytes.size()))});
		}
	}
	doc_.ReplacePages(std::move(infos), std::move(files), link, "image mode");
	return true;
}

void MainWindow::ChangeImageModeFromMenu(bool link) {
	if (link == doc_.LinkImages()) { UpdateUi(); return; }
	QString folder, err;
	if (link && !doc_.Proj().pages.empty()) {
		folder = QFileDialog::getExistingDirectory(this, T("Choose a folder for the images that were embedded in the project"));
		if (folder.isEmpty()) { UpdateUi(); return; }   // cancelled: keep the mode
	}
	if (!SetImageMode(link, folder, &err)) QMessageBox::warning(this, T("Suble"), T("Could not change the image connection mode:") + "\n" + err);
	UpdateUi();
}

void MainWindow::SetScrollStep(int pixels) {
	screen_->SetScrollStep(pixels);
	QSettings settings;
	settings.setValue("interface/scroll_step", screen_->ScrollStep());
}

void MainWindow::DetachScreen(bool detach) {
	// Aegisub video/detach: the screen goes into a window of its own and comes back when that window closes
	if (detach == detached_) return;
	QAction *action = actionByName("screen/detach");
	if (detach) {
		split_sizes_ = top_split_->sizes();
		auto *window = new QDialog(this);
		window->setObjectName("detachedScreen");
		window->setAttribute(Qt::WA_DeleteOnClose);
		window->setWindowFlag(Qt::WindowMinMaxButtonsHint, true);
		auto *lay = new QVBoxLayout(window);
		lay->setContentsMargins(0, 0, 0, 0);
		// The window has to be free to be made smaller than the screen asks for, which Aegisub works
		// around in its own way (`SetMinSize(1, 1)` once the dialog is up).
		lay->setSizeConstraint(QLayout::SetNoConstraint);
		window->setMinimumSize(1, 1);
		// The window keeps no maximum size of its own. Giving it one to tell Windows that a zoom may
		// make it larger than the display costs the maximise button -- a window with a maximum size
		// cannot be maximised -- and the desktop held the window to its work area regardless, so it
		// bought nothing. Telling Windows itself, through the MINMAXINFO it asks for, is the way to do
		// that, and it is not done here.
		right_sizes_ = right_split_->sizes();
		top_split_->widget(0)->setParent(nullptr);
		lay->addWidget(screen_block_);
		screen_block_->show();
		// With the screen gone the edit panel is no longer as tall as the picture, and Aegisub hands
		// the height that frees up to the subtitle grid (in `frame_main.cpp` the grid is the only one of
		// the three with a proportion, so it takes everything left over).
		right_split_->setStretchFactor(0, 0);
		right_split_->setStretchFactor(1, 1);
		if (QWidget *panel = top_split_->widget(0)) {
			// The panel is about to be as wide as the window, and at that width the edit box's buttons
			// may move up beside the margin boxes (subs_edit_box.cpp OnSize), which changes the height
			// it asks for. That happens as the posted layout passes run -- the moved buttons are shown
			// a moment later still -- so they are let run before the panel is measured, or the panel
			// is given the height it had with the buttons on a row of their own.
			for (int pass = 0; pass < 3; ++pass) QCoreApplication::sendPostedEvents();
			if (panel->layout()) panel->layout()->activate();
			const int all = right_split_->height();
			const int wants = panel->sizeHint().height();
			if (all > 0 && wants > 0) right_split_->setSizes({wants, std::max(0, all - wants)});
		}
		// Aegisub opens it at the size the video display had in the main window
		// (`SetMinClientSize(old_display->GetClientSize())`).
		window->resize(screen_block_->size().expandedTo(QSize(480, 360)));
		// Aegisub's detached window answers to the hotkeys as the main window does (it checks them
		// itself on every key, and the file's Default context is what it finds). Qt sends a window's
		// shortcuts to the actions that window holds, so the detached one is given them all.
		for (QAction *a : actions_) window->addAction(a);
		detached_ = window;
		detached_screen_ = window;
		connect(window, &QDialog::finished, this, [this] { DetachScreen(false); });
		window->show();
		// Free to be made larger than the display, which a zoom can ask for: the window keeps no
		// maximum size of its own, which would cost it the maximise button, and tells the desktop
		// itself instead. Asked for once the window is up, so the handle watched is the one it keeps.
		suble_qt::KeepItFreeToGrow(window);
		// Aegisub's window opens at the size the docked display had, and that display is exactly the
		// video at its zoom, so the picture keeps the zoom it was at and fills the window with no black
		// bars anywhere. Suble's docked screen is a pane of its own size that pages scroll through, so
		// to the same end the window is given the room the page wants at the zoom it is already at --
		// otherwise it opens letterboxed and the first zoom step snaps it to the page's real size.
		ApplyPaneSize(window_scale_, false);
		// A window that opens is never larger than the display it opens on. Aegisub's opens at the size
		// of its docked display, which the main window keeps within the display, so the question never
		// arises there; a page can be larger than any display, and a window taller than the screen puts
		// its own zoom box out of reach. The picture then takes the room there is, as it always does.
		// A zoom asked for later may still have the window grow past the display.
		const QRect room = (window->screen() ? window->screen() : QGuiApplication::primaryScreen())
		                       ->availableGeometry();
		const QSize frame = window->frameGeometry().size() - window->size();
		const QSize most(std::max(1, room.width() - frame.width()),
		                 std::max(1, room.height() - frame.height()));
		if (window->width() > most.width() || window->height() > most.height()) {
			window->resize(window->size().boundedTo(most));
			fit_active_ = true;
			FitDetached();
		}
		PlaceDetachedScreen(window);   // placed once it has the size it will have
	}
	else {
		QDialog *window = detached_screen_.data();
		detached_ = false;
		if (window) RememberDetachedScreen(window);
		screen_block_->setParent(nullptr);
		top_split_->insertWidget(0, screen_block_);
		screen_block_->show();
		if (split_sizes_.size() == top_split_->count()) top_split_->setSizes(split_sizes_);
		right_split_->setStretchFactor(0, 4);
		right_split_->setStretchFactor(1, 2);
		if (right_sizes_.size() == right_split_->count()) right_split_->setSizes(right_sizes_);
		if (window) {
			QSignalBlocker quiet(window);
			for (QAction *a : actions_) window->removeAction(a);
			suble_qt::LetItGoAgain(window);   // the desktop may hand this window's handle to another
			window->close();
		}
		detached_screen_ = nullptr;
	}
	// Aegisub keeps the state in `Video/Detached/Enabled`, which the dialog sets as it opens and
	// clears as it closes, so the screen is in its own window again next time the program starts.
	detach_wanted_ = detach;
	QSettings().setValue("screen/detached/enabled", detach);
	action->setChecked(detach);
	UpdateDetachedTitle();
	UpdateUi();
}

/// Aegisub titles the window after what is in it (`Video: <file name>`) and renames it whenever
/// another video is opened; Suble's screen shows the project's pages, so it carries that name.
void MainWindow::UpdateDetachedTitle() {
	QDialog *window = detached_screen_.data();
	if (!window) return;
	const QString name = path_.isEmpty() ? T("Untitled") : QFileInfo(path_).fileName();
	window->setWindowTitle(T("Screen") + ": " + name);
}

QRect MainWindow::DetachedRoom(QDialog *window) const {
	const QRect area = (window->screen() ? window->screen() : QGuiApplication::primaryScreen())
	                       ->availableGeometry();
	// Windows draws nothing in the outermost few pixels of a window's frame -- they are there to be
	// grabbed for resizing -- but a window is placed by that frame, so putting one at the display's
	// corner leaves its visible edge a few pixels short of it, and the title bar and everything under
	// it sit that much lower than they do maximised, where the desktop hides those pixels. Aegisub's
	// window ends up flush, so the room is widened by that much to put the visible edge there too.
	// The left border is invisible all the way, so its width is the depth of it.
	const int unseen = std::max(0, window->geometry().left() - window->frameGeometry().left());
	return area.adjusted(-unseen, -unseen, unseen, unseen);
}

void MainWindow::KeepDetachedOnDisplay(QDialog *window) {
	const QRect area = DetachedRoom(window);
	const QSize size = window->frameGeometry().size();
	// `PersistLocation`'s rule: the top left corner is brought onto the display, and the bottom right
	// one after it as far as that does not push the top left one off again. A window wider or taller
	// than the display -- which a zoom can ask for -- therefore sits at the display's own top left
	// corner.
	int at_x = std::max(window->x(), area.x()), at_y = std::max(window->y(), area.y());
	if (at_x + size.width() > area.right()) at_x = std::max(area.x(), area.right() - size.width());
	if (at_y + size.height() > area.bottom()) at_y = std::max(area.y(), area.bottom() - size.height());
	if (at_x != window->x() || at_y != window->y()) window->move(at_x, at_y);
}

void MainWindow::PlaceDetachedScreen(QDialog *window) {
	QSettings settings;
	const int x = settings.value("screen/detached/last_x", -1).toInt();
	const int y = settings.value("screen/detached/last_y", -1).toInt();
	if (x == -1 && y == -1) {
		// Aegisub's `Video/Detached/Last/X` and `/Y` start at -1, which it reads as "no place yet" and
		// centres the window on the one it belongs to (`PersistLocation`: `CenterOnParent`).
		window->move(frameGeometry().center() - QPoint(window->width() / 2, window->height() / 2));
	}
	else {
		window->move(x, y);   // the saved place first, so that it lands on the display it was on
	}
	KeepDetachedOnDisplay(window);
	if (settings.value("screen/detached/maximized", false).toBool())
		window->setWindowState(window->windowState() | Qt::WindowMaximized);
}

void MainWindow::RememberDetachedScreen(QDialog *window) {
	QSettings settings;
	const bool full = window->windowState() & Qt::WindowMaximized;
	settings.setValue("screen/detached/maximized", full);
	if (!full) {   // Aegisub's PersistLocation keeps where it was, not how big it was
		settings.setValue("screen/detached/last_x", window->pos().x());
		settings.setValue("screen/detached/last_y", window->pos().y());
	}
}

void MainWindow::ShowLine(int row) {
	if (row < 0 || row >= doc_.LineCount()) return;
	if (auto page = doc_.PageOfLine(row)) screen_->ScrollToPage(*page);
}

QDialog *MainWindow::StylingAssistant() {
	if (styling_assistant_ && styling_assistant_->isVisible()) {
		styling_assistant_->raise();
		styling_assistant_->activateWindow();
		return styling_assistant_;
	}
	auto *dialog = new StylingAssistantDialog(doc_, this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	dialog->on_show_line = [this](int row) { ShowLine(row); };
	styling_assistant_ = dialog;
	dialog->show();
	return dialog;
}

QDialog *MainWindow::TranslationAssistant() {
	if (translation_assistant_ && translation_assistant_->isVisible()) {
		translation_assistant_->raise();
		translation_assistant_->activateWindow();
		return translation_assistant_;
	}
	auto *dialog = new TranslationAssistantDialog(doc_, this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	dialog->on_show_line = [this](int row) { ShowLine(row); };
	if (!dialog->HasWork()) {
		// Aegisub says so instead of opening an empty assistant
		QMessageBox::information(this, T("Translation Assistant"), T("There is nothing to translate in the file."));
		delete dialog;
		return nullptr;
	}
	translation_assistant_ = dialog;
	dialog->show();
	return dialog;
}

void MainWindow::ChangeLanguage() {
	// Aegisub asks which language, then asks to restart
	QStringList codes = language::Available();
	QStringList names;
	for (QString const &code : codes) names << language::NameOf(code);
	const int current = std::max<int>(0, static_cast<int>(codes.indexOf(language::Current())));
	bool ok = false;
	const QString picked = pick_language
		? pick_language(names, current)
		: QInputDialog::getItem(this, T("Language"), T("Select the language of the interface:"),
		                        names, current, false, &ok);
	const int index = static_cast<int>(names.indexOf(picked));
	if (index < 0 || (!pick_language && !ok)) return;
	if (codes[index] == language::Current()) return;
	language::SetCurrent(codes[index]);

	const QString question = T("Suble needs to be restarted so that the new language can be applied. "
	                           "Restart now?");
	const bool restart = confirm_restart ? confirm_restart(question)
	                                     : QMessageBox::question(this, T("Restart Suble?"), question,
	                                                             QMessageBox::Yes | QMessageBox::No)
	                                       == QMessageBox::Yes;
	if (!restart) return;
	if (!ConfirmDiscard()) return;
	QProcess::startDetached(QCoreApplication::applicationFilePath(), {});
	QCoreApplication::quit();
}

MainWindow *MainWindow::NewWindow() {
	// Aegisub app/new_window: another window of the same application, with an empty script
	auto *window = new MainWindow;
	window->setAttribute(Qt::WA_DeleteOnClose);
	window->resize(size());
	if (isMaximized()) window->showMaximized();
	else window->show();
	return window;
}

void MainWindow::OpenUrl(QString const &url) {
	if (open_url) { open_url(url); return; }
	if (!QDesktopServices::openUrl(QUrl(url)))
		QMessageBox::warning(this, T("Suble"), T("Could not open the page:") + "\n" + url);
}

QDialog *MainWindow::ShowLog() {
	if (log_window_ && log_window_->isVisible()) {
		log_window_->raise();
		log_window_->activateWindow();
		return log_window_;
	}
	auto *window = new LogWindow(this);
	window->setAttribute(Qt::WA_DeleteOnClose);
	log_window_ = window;
	window->show();
	return window;
}

void MainWindow::SetTagMode(int mode) {
	// Aegisub grid/tag/cycle_hiding: the mode is saved and the status bar says what it is for ten seconds
	model_->SetTagMode(mode);
	QSettings().setValue("grid/hide_overrides", mode);
	ShowTagMode();
	static const char *const kMessages[3] = {"ASS Override Tag mode set to show full tags.",
	                                         "ASS Override Tag mode set to simplify tags.",
	                                         "ASS Override Tag mode set to hide tags."};
	statusBar()->showMessage(T(kMessages[std::clamp(mode, 0, 2)]), 10000);
}

void MainWindow::ShowTagMode() {
	static const char *const kNames[3] = {"grid/tags/show", "grid/tags/simplify", "grid/tags/hide"};
	// setChecked does not fire triggered, so the handlers stay quiet and the action group follows along
	for (int i = 0; i < 3; ++i) actionByName(kNames[i])->setChecked(model_->TagMode() == i);
}

void MainWindow::SetShowPagesInSlider(bool on) {
	QSettings().setValue("screen/slider_show_pages", on);
	ApplySliderTicks();
}

void MainWindow::ApplySliderTicks() {
	const bool on = QSettings().value("screen/slider_show_pages",
	                                  OptionsDialog::kDefaultShowPagesInSlider).toBool();
	// Aegisub marks the keyframes on the video slider; the slider is the page slider here, so every page
	// gets a tick. Too many pages would be a grey band, so the ticks thin out like Aegisub's do not.
	const int pages = seek_->maximum() - seek_->minimum() + 1;
	seek_->setTickInterval(pages > 60 ? (pages + 59) / 60 : 1);
	seek_->setTickPosition(on ? QSlider::TicksBelow : QSlider::NoTicks);
}

void MainWindow::SetShowToolbar(bool on) {
	// Aegisub option "App/Show Toolbar"
	QSettings().setValue("app/show_toolbar", on);
	if (toolbar_) toolbar_->setVisible(on);
}

void MainWindow::SetEditBarIconSize(int size) {
	// Suble's own, beside Aegisub's for the toolbar: the edit box's buttons wear their pictures at
	// this size, where Aegisub draws them at 16 and says no more about it.
	QSettings().setValue("app/edit_bar_icon_size", size);
	if (!edit_bar_) return;
	edit_bar_->SetIconSize(size);
	// The panel asks for different room now, so the panes are worked out again -- and the panel is
	// left the room it asks for, the way opening pages or a zoom step leaves it, rather than being
	// squeezed to what the picture has over. Squeezing is for the person's own pane size coming back
	// after a window resize; buttons that grew are not that, and the panel would be cut to nothing.
	// The layout is settled first, or the panel's new size is not there to be read.
	if (edit_bar_->layout()) edit_bar_->layout()->activate();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
	if (!shown_before_ || detached_) return;
	if (screen_->PageCount() == 0) {
		if (pin_pane_) ApplyPaneSize(window_scale_, false);
	} else if (!pane_target_.isEmpty()) {
		ApplyPaneSizePx(pane_target_.width(), pane_target_.height(), false);
		FitWidest();
	}
}

void MainWindow::SetToolbarIconSize(int size) {
	// Aegisub option "App/Toolbar Icon Size", which its toolbars follow as soon as it changes
	// (toolbar.cpp OnIconSizeChange). Only the main toolbar reads it there, and only here: the
	// visual tools keep the size they are drawn at, as Aegisub's do.
	QSettings().setValue("app/toolbar_icon_size", size);
	if (toolbar_) toolbar_->setIconSize(ToolbarIconSize());
}

void MainWindow::SetVisualToolsAutohide(bool on) {
	visual_autohide_ = on;
	QSettings().setValue("tool/visual_autohide", on);
	ApplyVisualToolsVisibility();
}

void MainWindow::ApplyInterfaceStyle() {
	// Aegisub's Interface page: the fonts of the grid and the edit box, and whether a click in the grid
	// takes the typing with it ("Subtitle/Grid/Focus Allow").
	QSettings settings;
	const QString face = settings.value("font/grid_face").toString();
	const int size = settings.value("font/grid_size", 9).toInt();   // Aegisub's "Subtitle/Grid/Font Size"

	QFont grid_font = face.isEmpty() ? QFont() : QFont(face);
	if (size > 0) grid_font.setPointSize(size);
	grid_->setFont(grid_font);
	grid_->setFocusPolicy(settings.value("grid/focus_allow", OptionsDialog::kDefaultFocusGridOnClick).toBool()
	                      ? Qt::StrongFocus : Qt::NoFocus);
	grid_->verticalHeader()->setDefaultSectionSize(QFontMetrics(grid_font).height() + 4);
	ApplyGridColumns();
	edit_box_->ReloadStyle();
	ApplyGridColours();
}

void MainWindow::ApplyGridColours() {
	// Aegisub paints the whole grid; here the delegate paints the cells and these two are the view's own.
	grid_delegate_->Reload();
	// Only the grid lines go through the style sheet: a style sheet makes Qt paint the selection itself,
	// which would cover the colours the delegate paints.
	grid_->setStyleSheet(QString("QTableView { gridline-color: %1; }")
	                     .arg(colours::Get("Subtitle Grid/Lines").name(QColor::HexRgb)));
	QPalette grid_palette = grid_->palette();
	grid_palette.setColor(QPalette::Base, colours::Get("Subtitle Grid/Background/Background"));
	grid_palette.setColor(QPalette::Text, colours::Get("Subtitle Grid/Standard"));
	grid_->setPalette(grid_palette);
	grid_->horizontalHeader()->setStyleSheet(
		QString("QHeaderView::section { background-color: %1; }")
		.arg(colours::Get("Subtitle Grid/Header").name(QColor::HexRgb)));
	grid_->viewport()->update();
}

void MainWindow::ApplyGridColumns() {
	if (!grid_ || !model_) return;
	// Aegisub gives every column the width of what is in it and leaves out the ones nobody uses
	// (grid_column.cpp Width: an empty column comes out zero wide).
	QSettings settings;
	const QStringList hidden = settings.value("grid/hidden_columns").toStringList();
	const int rows = model_->rowCount();
	for (int column = 0; column < DocumentModel::ColumnCount; ++column) {
		bool show = !DocumentModel::CanHide(column) || !hidden.contains(QString::number(column));
		// A column nobody filled takes no room, as in Aegisub; the number, the style and the text stay
		// whatever the script holds, so an empty one still shows its headings.
		if (show && DocumentModel::HidesWhenEmpty(column)) {
			show = false;
			for (int row = 0; row < rows && !show; ++row)
				show = !model_->index(row, column).data().toString().isEmpty();
		}
		grid_->setColumnHidden(column, !show);
	}
	grid_->resizeColumnsToContents();
	// room in the line number column for the warnings that will go there
	const int number_room = grid_->fontMetrics().height() * 2;
	grid_->setColumnWidth(DocumentModel::Number, grid_->columnWidth(DocumentModel::Number) + number_room);
}

QMenu *MainWindow::BuildGridHeaderMenu() {
	// Aegisub BaseGrid::OnShowColMenu: the columns that may be hidden, ticked when they are shown
	auto *menu = new QMenu(this);
	QSettings settings;
	QStringList hidden = settings.value("grid/hidden_columns").toStringList();
	for (int column = 0; column < DocumentModel::ColumnCount; ++column) {
		if (!DocumentModel::CanHide(column)) continue;
		const QString label = model_->headerData(column, Qt::Horizontal).toString();
		QAction *action = menu->addAction(label);
		action->setCheckable(true);
		action->setChecked(!hidden.contains(QString::number(column)));
		connect(action, &QAction::triggered, this, [this, column](bool on) {
			QSettings inner;
			QStringList list = inner.value("grid/hidden_columns").toStringList();
			list.removeAll(QString::number(column));
			if (!on) list << QString::number(column);
			inner.setValue("grid/hidden_columns", list);
			ApplyGridColumns();
		});
	}
	return menu;
}

void MainWindow::ApplyVisualToolsVisibility() {
	if (visual_tools_) visual_tools_->setVisible(!visual_autohide_ || screen_hovered_);
}

void MainWindow::SetWheelActions(int plain, int ctrl, int shift) {
	screen_->SetWheelActions(plain, ctrl, shift);
	QSettings settings;
	settings.setValue("screen/scroll_action", plain);
	settings.setValue("screen/ctrl_scroll_action", ctrl);
	settings.setValue("screen/shift_scroll_action", shift);
}

void MainWindow::SetSoftLineBreak(bool on) {
	edit_box_->soft_line_break = on;
	QSettings settings;
	settings.setValue("edit_box/soft_line_break", on);
}

void MainWindow::OpenOptions() {
	OptionsDialog dialog(screen_->ScrollStep(), edit_box_->soft_line_break, this);
	{
		QSettings settings;
		const char *const keys[3] = {"screen/scroll_action", "screen/ctrl_scroll_action", "screen/shift_scroll_action"};
		for (int i = 0; i < 3; ++i) dialog.SetWheelAction(i, settings.value(keys[i], OptionsDialog::kDefaultWheel[i]).toInt());
	}
	dialog.SetFitWidest(FitWidestOn());
	dialog.SetScreenSize(ConfiguredScreenSize().width(), ConfiguredScreenSize().height());
	dialog.SetDefaultZoomIndex(QSettings().value("interface/default_zoom", OptionsDialog::kDefaultZoomIndex).toInt());
	dialog.SetHideChar(model_->HideChar());
	dialog.SetAutosaveSeconds(suble_qt::Autosave::Seconds());
	{
		QSettings settings;
		dialog.SetShowPagesInSlider(settings.value("screen/slider_show_pages",
		                                           OptionsDialog::kDefaultShowPagesInSlider).toBool());
		dialog.SetVisualToolsAutohide(visual_autohide_);
		dialog.SetScreenshotPath(settings.value("path/screenshot",
		                                        QString::fromLatin1(OptionsDialog::kDefaultScreenshotPath)).toString());
		dialog.SetShowToolbar(settings.value("app/show_toolbar", OptionsDialog::kDefaultShowToolbar).toBool());
		dialog.SetToolbarIconSize(
		    settings.value("app/toolbar_icon_size", OptionsDialog::kDefaultToolbarIconSize).toInt());
		dialog.SetEditBarIconSize(
		    settings.value("app/edit_bar_icon_size", OptionsDialog::kDefaultEditBarIconSize).toInt());
		dialog.SetThemeMode(theme::Current());
		dialog.SetCallTips(EditBox::CallTipsEnabled());
		dialog.SetColourTheme(colours::CurrentTheme());
		for (QString const &name : colours::Names()) dialog.SetColour(name, colours::Get(name));
		dialog.SetHighlightCurrentPage(GridDelegate::HighlightsCurrentPage());
		dialog.SetSyntaxHighlighting(SyntaxHighlighter::Enabled());
		dialog.SetFocusGridOnClick(settings.value("grid/focus_allow",
		                                          OptionsDialog::kDefaultFocusGridOnClick).toBool());
		dialog.SetSkipWhitespace(settings.value("translation_assistant/skip_whitespace",
		                                        OptionsDialog::kDefaultSkipWhitespace).toBool());
		QFont grid_font = grid_->font();
		const QString grid_face = settings.value("font/grid_face").toString();
		if (!grid_face.isEmpty()) grid_font.setFamily(grid_face);
		dialog.SetGridFont(grid_font);
		dialog.SetEditBoxFont(edit_box_->font());
		dialog.SetDictionaryPath(settings.value("path/dictionary",
		                                        QString::fromLatin1(OptionsDialog::kDefaultDictionaryPath)).toString());
		dialog.SetLoadLinkedFiles(settings.value("app/load_linked_files",
		                                        OptionsDialog::kDefaultLoadLinked).toInt());
		dialog.SetUndoLevels(settings.value("limits/undo_levels", OptionsDialog::kDefaultUndoLevels).toInt());
		dialog.SetFitMinSize(settings.value("fit/min_size", OptionsDialog::kDefaultFitMinSize).toInt());
		dialog.SetShadedAreaAlpha(colours::ShadedAreaAlpha());
		dialog.SetMruFiles(MruLimit());
		dialog.SetAutosavePath(settings.value("path/autosave",
		                                      QString::fromLatin1(OptionsDialog::kDefaultAutosavePath)).toString());
		dialog.SetAutosaveEveryChange(settings.value("autosave/every_change",
		                                             OptionsDialog::kDefaultAutosaveEveryChange).toBool());
		dialog.SetBackupOnOpen(settings.value("autosave/backup", OptionsDialog::kDefaultBackupOn).toBool());
		dialog.SetBackupPath(settings.value("path/backup",
		                                    QString::fromLatin1(OptionsDialog::kDefaultBackupPath)).toString());
	}
	if (dialog.exec() == QDialog::Accepted) {
		{
			QSettings settings;
			settings.setValue("path/screenshot", dialog.ScreenshotPath());
			settings.setValue("app/load_linked_files", dialog.LoadLinkedFiles());
			settings.setValue("limits/undo_levels", dialog.UndoLevels());
			settings.setValue("fit/min_size", dialog.FitMinSize());
			colours::SetShadedAreaAlpha(dialog.ShadedAreaAlpha());
			settings.setValue("limits/mru", dialog.MruFiles());
			settings.setValue("path/dictionary", dialog.DictionaryPath());
			settings.setValue("app/call_tips", dialog.CallTips());
			// the theme first: it drops the colours set by hand, which the loop then puts back where
			// the person really changed one
			if (dialog.ColourTheme() != colours::CurrentTheme()) colours::SetTheme(dialog.ColourTheme());
			for (QString const &name : dialog.ColourNames()) {
				const QColor chosen = dialog.Colour(name);
				colours::Set(name, chosen == colours::ThemeColour(name) ? QColor() : chosen);
			}
			GridDelegate::SetHighlightsCurrentPage(dialog.HighlightCurrentPage());
			settings.setValue("subtitle/highlight_syntax", dialog.SyntaxHighlighting());
			settings.setValue("grid/focus_allow", dialog.FocusGridOnClick());
			settings.setValue("translation_assistant/skip_whitespace", dialog.SkipWhitespace());
			settings.setValue("font/grid_face", dialog.GridFont().family());
			settings.setValue("font/grid_size", dialog.GridFont().pointSize());
			settings.setValue("font/edit_box_face", dialog.EditBoxFont().family());
			settings.setValue("font/edit_box_size", dialog.EditBoxFont().pointSize());
			settings.setValue("path/autosave", dialog.AutosavePath());
			settings.setValue("autosave/every_change", dialog.AutosaveEveryChange());
			settings.setValue("autosave/backup", dialog.BackupOnOpen());
			settings.setValue("path/backup", dialog.BackupPath());
		}
		SetShowPagesInSlider(dialog.ShowPagesInSlider());
		SetVisualToolsAutohide(dialog.VisualToolsAutohide());
		SetShowToolbar(dialog.ShowToolbar());
		SetToolbarIconSize(dialog.ToolbarIconSize());
		SetEditBarIconSize(dialog.EditBarIconSize());
		if (dialog.ThemeMode() != theme::Current()) {
			theme::SetCurrent(dialog.ThemeMode());
			theme::Apply();
		}
		ApplyInterfaceStyle();
#ifdef SUBLE_HUNSPELL
		spell::Reload();   // the dictionaries may live somewhere else now
#endif
		doc_.SetUndoLevels(size_t(dialog.UndoLevels()));
		// A Recent list that is already longer is cut on the next file, as in Aegisub.
		QSettings().setValue("interface/default_zoom", dialog.DefaultZoomIndex());
		QSettings().setValue("screen/fit_widest", dialog.FitWidest());
		QSettings().setValue("screen/width", dialog.ScreenWidth());
		QSettings().setValue("screen/height", dialog.ScreenHeight());
		SetWheelActions(dialog.WheelAction(0), dialog.WheelAction(1), dialog.WheelAction(2));
		SetScrollStep(dialog.ScrollStep());
		SetSoftLineBreak(dialog.SoftLineBreak());
		const QString symbol = dialog.HideChar().isEmpty() ? QString::fromUtf8(DocumentModel::kDefaultHideChar)
		                                                   : dialog.HideChar();
		QSettings().setValue("grid/hide_overrides_char", symbol);
		model_->SetHideChar(symbol);
		suble_qt::Autosave::SetSeconds(dialog.AutosaveSeconds());
		ApplyAutosaveInterval();
		fit_active_ = true;
		FitWidest();
	}
}

void MainWindow::OpenFiles(QStringList const &paths) {
	// Aegisub keeps these lists sorted and takes the first file of a kind; its subtitle list is .ass, .srt,
	// .ssa, .sub, .ttxt, and Suble opens its projects and ASS scripts, as File > Open offers them.
	static const QStringList subtitles = {"suble", "ass", "ssa"};
	static const QStringList images = {"png", "jpg", "jpeg", "webp", "bmp", "gif"};
	QString subs;
	QStringList pages;
	for (QString const &given : paths) {
		const QFileInfo file(given);
		if (!file.exists() || !file.isFile()) continue;
		const QString ext = file.suffix().toLower();
		if (subs.isEmpty() && subtitles.contains(ext)) subs = file.absoluteFilePath();
		else if (images.contains(ext)) pages << file.absoluteFilePath();
	}
	if (!subs.isEmpty()) {
		QString err;
		if (!OpenFile(subs, &err))
			QMessageBox::warning(this, T("Suble"), T("Could not open the file:") + "\n" + err);
	}
	if (!pages.isEmpty()) {
		QString err;
		if (!AddImagesAsking(pages, &err) && !err.isEmpty())
			QMessageBox::warning(this, T("Suble"), T("Could not open the image:") + "\n" + err);
	}
}

void MainWindow::OpenImagesDialog() {
	QStringList paths = QFileDialog::getOpenFileNames(this, T("Open Image(s)"), QString(),
		T("Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif);;All files (*)"));
	if (paths.isEmpty()) return;
	QString err;
	if (!AddImagesAsking(paths, &err) && !err.isEmpty()) QMessageBox::warning(this, T("Suble"), T("Could not open the image:") + "\n" + err);
}

// ---- Recent files (Aegisub MRUManager: newest first, at most Limits/MRU = 16, a file that fails to open is removed) ----

namespace {
QString MruKey(std::string const &type) { return "mru/" + QString::fromStdString(type).toLower(); }
}

int MainWindow::MruLimit() {
	// Aegisub option "Limits/MRU"
	return std::clamp(QSettings().value("limits/mru", OptionsDialog::kDefaultMruFiles).toInt(), 0, 16);
}

QStringList MainWindow::RecentFiles(std::string const &type) {
	return QSettings().value(MruKey(type)).toStringList();
}

void MainWindow::RecentAdd(std::string const &type, QString const &path) {
	QString full = QFileInfo(path).absoluteFilePath();
	QStringList list = RecentFiles(type);
	list.removeAll(full);
	list.prepend(full);
	while (list.size() > MruLimit()) list.removeLast();
	QSettings().setValue(MruKey(type), list);
}

void MainWindow::RecentRemove(std::string const &type, QString const &path) {
	QStringList list = RecentFiles(type);
	list.removeAll(QFileInfo(path).absoluteFilePath());
	QSettings().setValue(MruKey(type), list);
}

void MainWindow::RefreshRecentMenus() {
	for (auto const &entry : recent_menus_) {
		QMenu *menu = entry.first;
		const std::string type = entry.second;
		for (QAction *old : menu->actions()) {
			actions_.remove(old->objectName());
			menu->removeAction(old);
			old->deleteLater();
		}
		const QStringList list = RecentFiles(type);
		if (list.isEmpty()) {
			QAction *empty = menu->addAction(T("Empty"));
			empty->setEnabled(false);
			continue;
		}
		for (int i = 0; i < list.size(); ++i) {
			const QString path = list[i];
			// "&1 name" for the first nine, then "10 name" (Aegisub MruMenu::Update)
			QAction *a = menu->addAction(QString(i <= 8 ? "&" : "") + QString::number(i + 1) + " " + QFileInfo(path).fileName());
			a->setObjectName(QString::fromStdString("recent/" + std::string(type == "Images" ? "images" : "subtitle")) + "/" + QString::number(i));
			actions_.insert(a->objectName(), a);
			connect(a, &QAction::triggered, this, [this, type, path] { OpenRecent(type, path); });
		}
	}
}

void MainWindow::OpenRecent(std::string const &type, QString const &path) {
	QString err;
	if (type == "Images") {
		if (!AddImagesAsking({path}, &err) && !err.isEmpty()) {
			RecentRemove(type, path);
			QMessageBox::warning(this, T("Suble"), T("Could not open the file:") + "\n" + err);
		}
		return;
	}
	if (!ConfirmDiscard()) return;
	if (!OpenFile(path, &err)) {
		RecentRemove(type, path);
		QMessageBox::warning(this, T("Suble"), T("Could not open the file:") + "\n" + err);
	}
}

bool MainWindow::ApplyScriptProperties(std::vector<std::pair<std::string, std::string>> const &values) {
	// Aegisub DialogProperties::OnOK: set the fields that differ, one undo step when any did.
	int count = 0;
	for (auto const &v : values) {
		if (doc_.Ass().GetScriptInfo(v.first) != v.second) {
			doc_.Edit().SetScriptInfo(v.first, v.second);
			++count;
		}
	}
	if (count) doc_.Commit("property changes", suble::DocumentChange::Kind::Everything);
	return count > 0;
}

void MainWindow::ScriptPropertiesDialog() {
	PropertiesDialog dialog(doc_.Ass(), this);
	if (dialog.exec() != QDialog::Accepted) return;
	ApplyScriptProperties(dialog.Values());
}

StyleManagerDialog *MainWindow::StylesManager() {
	if (auto *open = dynamic_cast<StyleManagerDialog *>(styles_manager_.data())) {
		open->raise();
		open->activateWindow();
		return open;
	}
	auto *dialog = new StyleManagerDialog(doc_, QFontDatabase::families(), this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	styles_manager_ = dialog;
	dialog->show();
	return dialog;
}

void MainWindow::OpenDialog() {
	if (!ConfirmDiscard()) return;
	QString path = QFileDialog::getOpenFileName(this, T("Open Subtitles"), QString(),
		T("Suble projects and ASS scripts (*.suble *.ass *.ssa);;All files (*)"));
	if (path.isEmpty()) return;
	QString err;
	if (!OpenFile(path, &err)) QMessageBox::warning(this, T("Suble"), T("Could not open the file:") + "\n" + err);
}

void MainWindow::SaveDialog(bool force_ask) {
	if (!WarnAbout(WarningsDialog::Moment::Save)) return;
	QString path = path_;
	if (path.isEmpty() || force_ask) {
		path = QFileDialog::getSaveFileName(this, T("Save Subtitles"), path_, T("Suble projects (*.suble)"));
		if (path.isEmpty()) return;
		if (!path.endsWith(suble::kProjectExtension, Qt::CaseInsensitive)) path += suble::kProjectExtension;
	}
	QString err;
	if (!SaveFile(path, &err)) QMessageBox::warning(this, T("Suble"), T("Could not save the file:") + "\n" + err);
}

void MainWindow::PinPaneSize() {
	// The screen keeps the size it was given whatever the window does, as Aegisub's docked video display
	// does: it pins itself to the zoom's size (SetMinClientSize == SetMaxClientSize in video_display.cpp)
	// and the panes around it take the change. A splitter would otherwise stretch its parts, and on
	// Windows the window gets its real size only after it is shown.
	if (!shown_before_ || detached_) return;
	if (screen_->PageCount() == 0) {
		// before any image: the Screen width and height options at the Default Zoom
		if (pin_pane_) ApplyPaneSize(window_scale_, false);
		return;
	}
	// with images: back to the size last asked for, which is the person's own when they dragged a
	// splitter and the zoom's when they did not
	if (pane_target_.isEmpty()) return;
	ApplyPaneSizePx(pane_target_.width(), pane_target_.height(), true);
	FitWidest();
}

void MainWindow::showEvent(QShowEvent *event) {
	QMainWindow::showEvent(event);
	if (shown_before_) return;
	shown_before_ = true;
	StartAutosave();
	// The room around the screen widget is measured from the laid-out window, so it is applied twice: the
	// first pass settles the layout, the second measures it (the same result as Reset Screen Pan).
	QTimer::singleShot(0, this, [this] {
		PinPaneSize();
		QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
		PinPaneSize();
	});
}

void MainWindow::resizeEvent(QResizeEvent *event) {
	QMainWindow::resizeEvent(event);
	if (!shown_before_ || detached_ || resizing_pane_) return;
	if (screen_->PageCount() == 0 && !pin_pane_) return;
	// after the layout has settled, so the room around the screen is measured as it will be
	resizing_pane_ = true;
	QTimer::singleShot(0, this, [this] {
		resizing_pane_ = false;
		PinPaneSize();
	});
}

void MainWindow::closeEvent(QCloseEvent *event) {
	if (!ConfirmDiscard()) {
		event->ignore();
		return;
	}
	// Aegisub's PersistLocation writes the window's place out as the window goes, so quitting while
	// the screen is detached still leaves it where the person put it.
	if (detached_ && detached_screen_) RememberDetachedScreen(detached_screen_.data());
	event->accept();
}

}
