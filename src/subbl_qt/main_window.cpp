#include "main_window.h"

#include "ass_dialogue.h"
#include "document_model.h"
#include "edit_box.h"
#include "i18n.h"
#include "screen_widget.h"
#include "subbl/document.h"

#include <QAction>
#include <QApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QSlider>
#include <QSplitter>
#include <QStatusBar>
#include <QCloseEvent>
#include <algorithm>
#include <QCollator>
#include <QIcon>
#include <QPixmap>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QSaveFile>
#include <QTableView>
#include <QToolBar>
#include <QVBoxLayout>

namespace subbl_qt {

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
	setWindowTitle(T("Untitled - Subbl"));
	resize(1280, 800);
	BuildMenus();
	BuildToolBar();
	BuildCentral();
	doc_.NewEmpty();
	model_ = new DocumentModel(doc_, this);
	grid_->setModel(model_);
	grid_->horizontalHeader()->setStretchLastSection(true);
	WireActions();
	doc_.Subscribe([this](subbl::DocumentChange const &c) { OnDocumentChanged(c); });
	UpdateUi();
	statusBar()->showMessage(T("Ready"));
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
	pages_->setIconSize(QSize(96, 128));
	pages_->setMovement(QListView::Static);
	pages_->setUniformItemSizes(false);

	visual_tools_ = new QToolBar(T("Visual tools"));
	visual_tools_->setObjectName("visualToolsBar");
	visual_tools_->setOrientation(Qt::Vertical);
	visual_tools_->setMovable(false);
	for (const char *name : {"visual/standard", "visual/move", "visual/resize"}) {
		auto *a = AddAction(nullptr, name, T(name));
		visual_tools_->addAction(a);
	}

	screen_ = new ScreenWidget;
	screen_->setObjectName("screen");
	screen_->setMinimumSize(200, 150);
	screen_->SetRenderer(&renderer_);

	auto *screen_row = new QWidget;
	auto *row = new QHBoxLayout(screen_row);
	row->setContentsMargins(0, 0, 0, 0);
	row->setSpacing(0);
	row->addWidget(visual_tools_);
	row->addWidget(screen_, 1);

	seek_ = new QSlider(Qt::Horizontal);
	seek_->setObjectName("seekBar");
	seek_->setEnabled(false);
	seek_->setRange(0, 0);

	edit_box_ = new EditBox;
	edit_box_->setObjectName("editBox");
	edit_box_->setMaximumHeight(110);
	edit_box_->setPlaceholderText(T("Enter the text of the selected line"));

	grid_ = new QTableView;
	grid_->setObjectName("grid");
	grid_->setSelectionBehavior(QAbstractItemView::SelectRows);
	grid_->setSelectionMode(QAbstractItemView::ExtendedSelection);
	grid_->setEditTriggers(QAbstractItemView::NoEditTriggers);
	grid_->verticalHeader()->hide();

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


// ---- Wiring ----

void MainWindow::WireActions() {
	auto on = [this](const char *name, auto fn) {
		QAction *a = actionByName(name);
		a->setEnabled(true);
		connect(a, &QAction::triggered, this, fn);
	};
	on("subtitle/new", [this] { NewDocument(); });
	on("subtitle/open", [this] { OpenDialog(); });
	on("subtitle/save", [this] { SaveDialog(false); });
	on("subtitle/save/as", [this] { SaveDialog(true); });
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
	on("screen/zoom/in", [this] { screen_->SetZoom(screen_->Zoom() * 1.25); });
	on("screen/zoom/out", [this] { screen_->SetZoom(screen_->Zoom() / 1.25); });
	on("screen/zoom/50", [this] { screen_->SetZoom(0.5); });
	on("screen/zoom/100", [this] { screen_->SetZoom(1.0); });
	on("screen/zoom/200", [this] { screen_->SetZoom(2.0); });
	on("screen/reset_pan", [this] { screen_->ResetPan(); });
	on("edit/line/delete", [this] { doc_.DeleteLines(doc_.Selection()); });

	edit_box_->on_commit = [this] {
		int next = doc_.ActiveRow() + 1;
		if (next < doc_.LineCount()) doc_.SetSelection({next}, next);
	};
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
		const bool guard = syncing_;
		syncing_ = true;
		pages_->setCurrentRow(int(page));
		seek_->setValue(int(page));
		syncing_ = guard;
	};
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
		pages_->setCurrentRow(value);
		syncing_ = false;
		screen_->ScrollToPage(size_t(value));
	});
	connect(grid_->selectionModel(), &QItemSelectionModel::selectionChanged, this,
	        [this] { SyncSelectionToDocument(); });
	connect(grid_->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
	        [this] { SyncSelectionToDocument(); });
}

void MainWindow::OnDocumentChanged(subbl::DocumentChange const &change) {
	using Kind = subbl::DocumentChange::Kind;
	const bool guard = syncing_;
	syncing_ = true;
	model_->Refresh(change);
	syncing_ = guard;
	if (change.kind != Kind::LineText && change.kind != Kind::Saved) SyncSelectionFromDocument();
	if (change.kind == Kind::Everything || change.kind == Kind::Pages) RefreshPages();
	if (change.kind != Kind::Selection && change.kind != Kind::Saved) RefreshOverlay();
	if (change.kind != Kind::LineText && change.kind != Kind::Saved) FollowSelection();
	LoadEditBox();
	UpdateUi();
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
	pages_->setCurrentRow(int(*page));
	seek_->setValue(int(*page));
	syncing_ = guard;
}

void MainWindow::RefreshOverlay() {
	if (screen_->PageCount() == 0) return;
	renderer_.SetScript(doc_.ScriptText());
	screen_->InvalidateOverlays();
}

void MainWindow::RefreshPages() {
	auto const &pages = doc_.Proj().pages;
	std::vector<QImage> images;
	std::vector<subbl::Page> sizes;
	QHash<QString, QImage> used;
	for (size_t i = 0; i < pages.size(); ++i) {
		QString key = QString::fromStdString(pages[i].source);
		QImage img = image_cache_.value(key);
		if (img.isNull()) {
			if (auto const *file = doc_.FindPageFile(i))
				img = QImage::fromData(reinterpret_cast<const uchar *>(file->data.data()), int(file->data.size()));
			else if (!pages[i].embedded)
				img = QImage(key);
		}
		used.insert(key, img);
		images.push_back(img);
		sizes.push_back({pages[i].width, pages[i].height});
	}
	image_cache_ = used;   // drops images of pages that are gone

	const bool guard = syncing_;
	syncing_ = true;
	pages_->clear();
	for (size_t i = 0; i < images.size(); ++i) {
		auto *item = new QListWidgetItem(QString::number(i + 1));
		if (!images[i].isNull())
			item->setIcon(QIcon(QPixmap::fromImage(images[i].scaled(96, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation))));
		pages_->addItem(item);
	}
	seek_->setEnabled(images.size() > 1);
	seek_->setRange(0, images.empty() ? 0 : int(images.size()) - 1);
	screen_->SetPages(std::move(images), std::move(sizes));
	if (screen_->PageCount()) {
		pages_->setCurrentRow(int(screen_->CurrentPage()));
		seek_->setValue(int(screen_->CurrentPage()));
	}
	syncing_ = guard;
	actionByName("screen/close")->setEnabled(!pages.empty());
	renderer_.SetScript(doc_.ScriptText());
	screen_->InvalidateOverlays();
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

void MainWindow::LoadEditBox() {
	const bool guard = syncing_;
	syncing_ = true;
	int row = doc_.ActiveRow();
	AssDialogue *line = row >= 0 ? doc_.Line(row) : nullptr;
	edit_box_->setEnabled(line != nullptr);
	QString text = line ? QString::fromStdString(line->Text.get()) : QString();
	if (edit_box_->toPlainText() != text) edit_box_->setPlainText(text);
	syncing_ = guard;
}

void MainWindow::UpdateUi() {
	QString name = path_.isEmpty() ? T("Untitled") : QFileInfo(path_).fileName();
	setWindowTitle(name + "[*] - Subbl");
	setWindowModified(doc_.IsModified());
	auto set = [this](const char *action, bool enabled, QString const &text) {
		QAction *a = actionByName(action);
		a->setEnabled(enabled);
		a->setText(text);
	};
	QString u = QString::fromStdString(doc_.UndoDescription());
	QString r = QString::fromStdString(doc_.RedoDescription());
	set("edit/undo", doc_.CanUndo(), u.isEmpty() ? T("&Undo") : T("&Undo") + " " + u);
	set("edit/redo", doc_.CanRedo(), r.isEmpty() ? T("&Redo") : T("&Redo") + " " + r);
	const bool has_selection = !doc_.Selection().empty();
	actionByName("edit/line/delete")->setEnabled(has_selection);
	statusBar()->showMessage(T("%1 lines").replace("%1", QString::number(doc_.LineCount())));
}

// ---- Files ----

bool MainWindow::NewDocument() {
	if (!ConfirmDiscard()) return false;
	path_.clear();
	doc_.NewEmpty();
	RefreshPages();
	UpdateUi();
	return true;
}

bool MainWindow::OpenFile(QString const &path, QString *error) {
	auto fail = [&](QString const &why) { if (error) *error = why; return false; };
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly)) return fail(file.errorString());
	QByteArray bytes = file.readAll();
	std::string data(bytes.constData(), static_cast<size_t>(bytes.size()));
	std::string err;
	const bool project = path.endsWith(subbl::kProjectExtension, Qt::CaseInsensitive);
	if (!(project ? doc_.OpenProject(data, err) : doc_.OpenScript(data, err)))
		return fail(QString::fromStdString(err));
	// An imported ASS script has no project yet, so Save asks for a .subbl name.
	path_ = project ? path : QString();
	doc_.SetSelection(doc_.LineCount() > 0 ? std::vector<int>{0} : std::vector<int>{}, 0);
	RefreshPages();
	FollowSelection();
	UpdateUi();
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
	UpdateUi();
	return true;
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

bool MainWindow::OpenImages(QStringList const &paths, QString *error) {
	QStringList sorted = paths;
	QCollator collator;
	collator.setNumericMode(true);
	collator.setCaseSensitivity(Qt::CaseInsensitive);
	std::sort(sorted.begin(), sorted.end(), [&](QString const &a, QString const &b) {
		return collator.compare(QFileInfo(a).fileName(), QFileInfo(b).fileName()) < 0;
	});
	std::vector<subbl::PageInfo> pages;
	std::vector<subbl::ZipEntry> files;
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
			if (error) *error = path + ": " + T("not an image Subbl can read");
			return false;
		}
		QString name = QFileInfo(path).fileName();
		QString safe = name;
		for (QChar &c : safe) if (!(c.isLetterOrNumber() && c.unicode() < 128) && c != '.' && c != '-' && c != '_') c = '_';
		QString entry = QString("pages/%1-%2").arg(++counter, 3, 10, QChar('0')).arg(safe);
		subbl::PageInfo info;
		info.name = name.toStdString();
		info.source = entry.toStdString();
		info.embedded = true;
		info.width = img.width();
		info.height = img.height();
		pages.push_back(info);
		files.push_back({entry.toStdString(), std::string(bytes.constData(), size_t(bytes.size()))});
	}
	doc_.AddPages(std::move(pages), std::move(files));
	return true;
}

void MainWindow::OpenImagesDialog() {
	QStringList paths = QFileDialog::getOpenFileNames(this, T("Open Image(s)"), QString(),
		T("Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif);;All files (*)"));
	if (paths.isEmpty()) return;
	QString err;
	if (!OpenImages(paths, &err)) QMessageBox::warning(this, T("Subbl"), T("Could not open the image:") + "\n" + err);
}

void MainWindow::OpenDialog() {
	if (!ConfirmDiscard()) return;
	QString path = QFileDialog::getOpenFileName(this, T("Open Subtitles"), QString(),
		T("Subbl projects and ASS scripts (*.subbl *.ass *.ssa);;All files (*)"));
	if (path.isEmpty()) return;
	QString err;
	if (!OpenFile(path, &err)) QMessageBox::warning(this, T("Subbl"), T("Could not open the file:") + "\n" + err);
}

void MainWindow::SaveDialog(bool force_ask) {
	QString path = path_;
	if (path.isEmpty() || force_ask) {
		path = QFileDialog::getSaveFileName(this, T("Save Subtitles"), path_, T("Subbl projects (*.subbl)"));
		if (path.isEmpty()) return;
		if (!path.endsWith(subbl::kProjectExtension, Qt::CaseInsensitive)) path += subbl::kProjectExtension;
	}
	QString err;
	if (!SaveFile(path, &err)) QMessageBox::warning(this, T("Subbl"), T("Could not save the file:") + "\n" + err);
}

void MainWindow::closeEvent(QCloseEvent *event) {
	if (ConfirmDiscard()) event->accept();
	else event->ignore();
}

}
