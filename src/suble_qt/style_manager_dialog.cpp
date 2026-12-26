#include "style_manager_dialog.h"

#include "icons.h"

#include "i18n.h"
#include "options.h"
#include "paths.h"
#include "style_editor_dialog.h"
#include "suble/document.h"
#include "suble/styles.h"

#include "ass_dialogue.h"
#include "ass_file.h"

#include <libaegisub/path.h>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <utility>

namespace suble_qt {

namespace {

QString Q(std::string const& s) { return QString::fromStdString(s); }
std::string S(QString const& s) { return s.toStdString(); }

bool user_dir_set = false;

void EnsureUserDir() {
	if (user_dir_set) return;
	paths::Init();   // ?user holds catalog/, dictionaries/ and autosave/
	user_dir_set = true;
}

template <class Func>
std::string UniqueName(Func exists, std::string const& source) {
	if (!exists(source)) return source;
	std::string name = S(T("%1 - Copy").arg(Q(source)));
	for (int i = 2; exists(name); ++i)
		name = S(T("%1 - Copy (%2)").arg(Q(source)).arg(i));
	return name;
}

QString DeletePrompt(int n) {
	return n == 1 ? T("Are you sure you want to delete this style?")
	              : T("Are you sure you want to delete these %1 styles?").arg(n);
}

}

void StyleList::keyPressEvent(QKeyEvent *event) {
	if (event->key() == Qt::Key_Delete && on_delete) on_delete();
	else if (event->matches(QKeySequence::Copy) && on_copy) on_copy();
	else if (event->matches(QKeySequence::Paste) && on_paste) on_paste();
	else QListWidget::keyPressEvent(event);
}

void StyleManagerDialog::SetUserDir(QString const& dir) {
	if (dir.isEmpty()) {
		// back to the folders the person really uses
		user_dir_set = false;
		paths::Init();
		user_dir_set = true;
		return;
	}
	if (!config::path) config::path = new agi::Path;
	// the whole user folder, so ?user, ?cache and ?state stay in step (libaegisub Path::SetUserDir)
	config::path->SetUserDir(agi::fs::path(S(dir)));
	user_dir_set = true;
}

QPushButton *StyleManagerDialog::Add(QWidget *parent, QString const& object, QString const& label) {
	auto *b = new QPushButton(label, parent);
	b->setObjectName(object);
	buttons_ << b;
	return b;
}

QPushButton *StyleManagerDialog::button(QString const& name) const {
	for (auto *b : buttons_) if (b->objectName() == name) return b;
	return nullptr;
}

StyleManagerDialog::StyleManagerDialog(suble::Document &doc, QStringList const& fonts, QWidget *parent)
: QDialog(parent), doc_(doc), fonts_(fonts) {
	setWindowTitle(T("Styles Manager"));
	setWindowIcon(Icon("style_toolbutton"));   // as Aegisub's dialog_style_manager.cpp: SetIcons(GETICONS(style_toolbutton))
	EnsureUserDir();

	confirm = [this](QString const& title, QString const& text) {
		return QMessageBox::question(this, title, text, QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes;
	};
	ask_name = [this](QString const& title, QString const& label) {
		bool ok = false;
		QString name = QInputDialog::getText(this, title, label, QLineEdit::Normal, QString(), &ok);
		return ok ? name : QString();
	};
	ask_rename = [this](QString const& title, QString const& text) {
		return static_cast<int>(QMessageBox::question(this, title, text,
			QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel));
	};
	warn = [this](QString const& title, QString const& text) { QMessageBox::warning(this, title, text); };
	pick_file = [this] {
		return QFileDialog::getOpenFileName(this, T("Open Subtitles File"), QString(),
			T("Suble projects and ASS scripts (*.suble *.ass *.ssa);;All files (*)"));
	};
	pick_styles = [this](QStringList const& names) {
		QDialog d(this);
		d.setWindowTitle(T("Import Styles"));
		auto *lay = new QVBoxLayout(&d);
		lay->addWidget(new QLabel(T("Choose styles to import:"), &d));
		auto *list = new QListWidget(&d);
		list->setSelectionMode(QAbstractItemView::ExtendedSelection);
		list->addItems(names);
		lay->addWidget(list);
		auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
		QObject::connect(box, &QDialogButtonBox::accepted, &d, &QDialog::accept);
		QObject::connect(box, &QDialogButtonBox::rejected, &d, &QDialog::reject);
		lay->addWidget(box);
		QStringList picked;
		if (d.exec() == QDialog::Accepted)
			for (auto *item : list->selectedItems()) picked << item->text();
		return picked;
	};
	run_editor = [this](AssStyle const& initial, std::function<bool(AssStyle const&)> apply) {
		// modeless, like the colour picker: several editors can be open while the manager is used
		auto *editor = new StyleEditorDialog(initial, fonts_, this);
		editor->setAttribute(Qt::WA_DeleteOnClose);
		editor->on_apply = apply;
		editor->show();
	};

	// Catalog
	auto *catalog_box = new QGroupBox(T("Catalog of available storages"), this);
	auto *catalog_lay = new QHBoxLayout(catalog_box);
	catalog_ = new QComboBox(catalog_box);
	catalog_->setObjectName("catalog");
	catalog_lay->addWidget(catalog_, 1);
	auto *cat_new = Add(catalog_box, "catalog.new", T("New"));
	auto *cat_del = Add(catalog_box, "catalog.delete", T("Delete"));
	catalog_lay->addWidget(cat_new);
	catalog_lay->addWidget(cat_del);

	auto make_side = [&](QString const& title, bool storage, StyleList *&list) {
		const QString p = storage ? "storage." : "current.";
		auto *box = new QGroupBox(title, this);
		auto *lay = new QVBoxLayout(box);
		auto *row = new QHBoxLayout;
		list = new StyleList(box);
		list->setObjectName(storage ? "storage" : "current");
		list->setSelectionMode(QAbstractItemView::ExtendedSelection);
		list->setMinimumSize(240, 250);
		row->addWidget(list, 1);
		auto *moves = new QVBoxLayout;
		moves->addStretch(1);
		struct M { const char *name; const char *label; const char *tip; };
		static const M ms[] = {{"up", "\xE2\x86\x91", "Move style up"}, {"down", "\xE2\x86\x93", "Move style down"},
		                       {"top", "\xE2\xA4\x92", "Move style to top"}, {"bottom", "\xE2\xA4\x93", "Move style to bottom"},
		                       {"sort", "A-Z", "Sort styles alphabetically"}};
		static const int types[] = {0, 2, 1, 3, 4};
		for (int i = 0; i < 5; ++i) {
			auto *b = Add(box, p + ms[i].name, QString::fromUtf8(ms[i].label));
			b->setToolTip(T(ms[i].tip));
			b->setFixedWidth(40);
			moves->addWidget(b);
			const int type = types[i];
			QObject::connect(b, &QPushButton::clicked, this, [this, storage, type] { Move(storage, type); });
		}
		moves->addStretch(1);
		row->addLayout(moves);
		lay->addLayout(row, 1);
		return std::make_pair(box, lay);
	};

	auto [storage_box, storage_lay] = make_side(T("Storage"), true, storage_list_);
	auto [current_box, current_lay] = make_side(T("Current script"), false, current_list_);

	auto *to_current = Add(storage_box, "storage.move", T("Copy to &current script ->"));
	storage_lay->addWidget(to_current);
	auto *to_storage = Add(current_box, "current.move", T("<- Copy to &storage"));
	auto *import = Add(current_box, "current.import", T("&Import from script..."));
	auto *mi = new QHBoxLayout;
	mi->addWidget(to_storage, 1);
	mi->addWidget(import, 1);
	current_lay->addLayout(mi);

	auto edit_row = [&](QWidget *parent, QString const& p) {
		auto *row = new QHBoxLayout;
		for (auto const& n : {QString("new"), QString("edit"), QString("copy"), QString("delete")}) {
			QString label = n == "new" ? T("&New") : n == "edit" ? T("&Edit") : n == "copy" ? T("&Copy") : T("&Delete");
			row->addWidget(Add(parent, p + n, label), 1);
		}
		return row;
	};
	storage_lay->addLayout(edit_row(storage_box, "storage."));
	current_lay->addLayout(edit_row(current_box, "current."));

	auto *close = new QPushButton(T("Close"), this);
	close->setDefault(true);
	QObject::connect(close, &QPushButton::clicked, this, &QDialog::reject);

	auto *sides = new QHBoxLayout;
	sides->addWidget(storage_box);
	sides->addWidget(current_box);
	auto *main = new QVBoxLayout(this);
	main->addWidget(catalog_box);
	main->addLayout(sides, 1);
	auto *bottom = new QHBoxLayout;
	bottom->addStretch(1);
	bottom->addWidget(close);
	main->addLayout(bottom);

	auto connect = [this](QString const& name, std::function<void()> fn) {
		QObject::connect(button(name), &QPushButton::clicked, this, [fn] { fn(); });
	};
	connect("catalog.new", [this] { CatalogNew(); });
	connect("catalog.delete", [this] { CatalogDelete(); });
	connect("storage.move", [this] { CopyToCurrent(); });
	connect("current.move", [this] { CopyToStorage(); });
	connect("storage.new", [this] { StorageNew(); });
	connect("storage.edit", [this] { StorageEdit(); });
	connect("storage.copy", [this] { StorageCopy(); });
	connect("storage.delete", [this] { StorageDelete(); });
	connect("current.new", [this] { CurrentNew(); });
	connect("current.edit", [this] { CurrentEdit(); });
	connect("current.copy", [this] { CurrentCopy(); });
	connect("current.delete", [this] { CurrentDelete(); });
	connect("current.import", [this] { CurrentImport(); });

	storage_list_->on_delete = [this] { StorageDelete(); };
	storage_list_->on_copy = [this] { ClipboardCopy(true); };
	storage_list_->on_paste = [this] { ClipboardPaste(true); };
	current_list_->on_delete = [this] { CurrentDelete(); };
	current_list_->on_copy = [this] { ClipboardCopy(false); };
	current_list_->on_paste = [this] { ClipboardPaste(false); };
	QObject::connect(storage_list_, &QListWidget::itemSelectionChanged, this, [this] { UpdateButtons(); });
	QObject::connect(current_list_, &QListWidget::itemSelectionChanged, this, [this] { UpdateButtons(); });
	QObject::connect(storage_list_, &QListWidget::itemDoubleClicked, this, [this] { StorageEdit(); });
	QObject::connect(current_list_, &QListWidget::itemDoubleClicked, this, [this] { CurrentEdit(); });
	QObject::connect(catalog_, QOverload<int>::of(&QComboBox::activated), this, [this] { ChangeCatalog(); });

	LoadCatalogs();
	LoadCurrent();

	subscription_ = doc_.Subscribe([this](suble::DocumentChange const& change) {
		using K = suble::DocumentChange::Kind;
		if (refreshing_) return;
		if (change.kind == K::Styles || change.kind == K::Everything) LoadCurrent();
		else if (change.kind == K::Selection || change.kind == K::LineText) {
			if (AssDialogue *line = doc_.Line(doc_.ActiveRow())) Select(current_list_, {Q(line->Style)});
		}
	});
}

StyleManagerDialog::~StyleManagerDialog() {
	doc_.Unsubscribe(subscription_);
}

bool StyleManagerDialog::Confirm(QString const& title, QString const& text) { return confirm(title, text); }

AssStyle *StyleManagerDialog::Find(std::string const& name) const {
	return const_cast<AssFile &>(doc_.Ass()).GetStyle(name);
}

std::vector<int> StyleManagerDialog::Sel(QListWidget *list) const {
	std::vector<int> rows;
	for (auto *item : list->selectedItems()) rows.push_back(list->row(item));
	std::sort(rows.begin(), rows.end());
	return rows;
}

void StyleManagerDialog::Select(QListWidget *list, QStringList const& names) {
	QSignalBlocker block(list);
	list->clearSelection();
	for (auto const& n : names) {
		// Aegisub's SetStringSelection: exact match
		auto found = list->findItems(n, Qt::MatchExactly);
		if (!found.isEmpty()) found.first()->setSelected(true);
	}
	UpdateButtons();
}

void StyleManagerDialog::LoadCatalogs() {
	agi::fs::CreateDirectory(config::path->Decode("?user/catalog/"));
	catalog_->clear();
	for (auto const& c : AssStyleStorage::GetCatalogs()) catalog_->addItem(Q(c));
	if (catalog_->count() == 0) {
		store_.LoadCatalog("Default");
		store_.push_back(std::make_unique<AssStyle>());
		store_.Save();
		catalog_->addItem("Default");
	}
	std::string pick = doc_.Ass().Properties.style_storage;
	if (pick.empty()) pick = "Default";
	int opt = catalog_->findText(Q(pick), Qt::MatchFixedString);
	catalog_->setCurrentIndex(opt < 0 ? 0 : opt);
	ChangeCatalog();
}

void StyleManagerDialog::ChangeCatalog() {
	std::string catalog = S(catalog_->currentText());
	doc_.Edit().Properties.style_storage = catalog;
	store_.LoadCatalog(catalog);
	UpdateStorage();
}

void StyleManagerDialog::UpdateStorage() {
	store_.Save();
	QSignalBlocker block(storage_list_);
	storage_list_->clear();
	for (auto const& n : store_.GetNames()) storage_list_->addItem(Q(n));
	UpdateButtons();
}

void StyleManagerDialog::LoadCurrent() {
	QSignalBlocker block(current_list_);
	current_list_->clear();
	current_names_.clear();
	for (auto &style : doc_.Ass().Styles) {
		current_list_->addItem(Q(style.name));
		current_names_.push_back(style.name);
	}
	if (AssDialogue *line = doc_.Line(doc_.ActiveRow())) {
		auto found = current_list_->findItems(Q(line->Style), Qt::MatchExactly);
		if (!found.isEmpty()) found.first()->setSelected(true);
	}
	else if (current_list_->count()) current_list_->item(0)->setSelected(true);
	UpdateButtons();
}

void StyleManagerDialog::UpdateButtons() {
	button("catalog.delete")->setEnabled(catalog_->count() > 1);
	auto side = [&](bool storage) {
		QListWidget *list = storage ? static_cast<QListWidget *>(storage_list_) : current_list_;
		const QString p = storage ? "storage." : "current.";
		auto sels = Sel(list);
		const int n = static_cast<int>(sels.size());
		button(p + "edit")->setEnabled(n == 1);
		button(p + "copy")->setEnabled(n == 1);
		button(p + "delete")->setEnabled(n > 0);
		button(p + "move")->setEnabled(n > 0);
		bool cont = true;
		for (int i = 1; i < n; ++i) if (sels[i] != sels[i - 1] + 1) { cont = false; break; }
		const int first = n ? sels.front() : -1, last = n ? sels.back() : -1, items = list->count();
		const bool up = cont && first > 0, down = cont && last != -1 && last < items - 1;
		button(p + "up")->setEnabled(up);
		button(p + "top")->setEnabled(up);
		button(p + "down")->setEnabled(down);
		button(p + "bottom")->setEnabled(down);
		button(p + "sort")->setEnabled(items > 1);
	};
	side(true);
	side(false);
}

void StyleManagerDialog::CatalogNew() {
	QString name = ask_name(T("New catalog entry"), T("New storage name:"));
	if (name.isEmpty()) return;
	int bad = 0;
	for (QChar &c : name)
		if (QString("<>:\"/\\|?*").contains(c)) { c = '_'; ++bad; }
	if (catalog_->findText(name, Qt::MatchFixedString) >= 0) {
		warn(T("Catalog name conflict"), T("A catalog with that name already exists."));
		return;
	}
	if (bad)
		warn(T("Invalid characters"), T("The specified catalog name contains one or more illegal characters. They have been replaced with underscores instead.\nThe catalog has been renamed to \"%1\".").arg(name));
	catalog_->addItem(name);
	catalog_->setCurrentIndex(catalog_->count() - 1);
	ChangeCatalog();
}

void StyleManagerDialog::CatalogDelete() {
	if (catalog_->count() == 1) return;
	QString name = catalog_->currentText();
	if (!Confirm(T("Confirm delete"), T("Are you sure you want to delete the storage \"%1\" from the catalog?").arg(name))) return;
	agi::fs::Remove(config::path->Decode("?user/catalog/" + S(name) + ".sty"));
	catalog_->removeItem(catalog_->currentIndex());
	catalog_->setCurrentIndex(0);
	ChangeCatalog();
}

void StyleManagerDialog::CopyToStorage() {
	QStringList copied;
	for (int row : Sel(current_list_)) {
		AssStyle *src = Find(current_names_.at(row));
		if (!src) continue;
		if (AssStyle *existing = store_.GetStyle(src->name)) {
			if (Confirm(T("Style name collision"), T("There is already a style with the name \"%1\" in the current storage. Overwrite?").arg(Q(src->name)))) {
				*existing = *src;
				copied << Q(src->name);
			}
		}
		else {
			store_.push_back(std::make_unique<AssStyle>(*src));
			copied << Q(src->name);
		}
	}
	UpdateStorage();
	Select(storage_list_, copied);
}

void StyleManagerDialog::CopyToCurrent() {
	QStringList copied;
	std::vector<AssStyle> put;
	for (int row : Sel(storage_list_)) {
		AssStyle *src = store_[row];
		if (Find(src->name)) {
			if (!Confirm(T("Style name collision"), T("There is already a style with the name \"%1\" in the current script. Overwrite?").arg(Q(src->name)))) continue;
		}
		put.push_back(*src);
		copied << Q(src->name);
	}
	AssFile &edit = doc_.Edit();
	for (auto const& s : put) suble::PutStyle(edit, s);
	refreshing_ = true;
	doc_.Commit("style copy", suble::DocumentChange::Kind::Styles);
	refreshing_ = false;
	LoadCurrent();
	Select(current_list_, copied);
}

void StyleManagerDialog::EditStorage(bool existing, bool copy) {
	AssStyle initial;
	std::string original;
	auto sels = Sel(storage_list_);
	if (existing) {
		if (sels.size() != 1) return;
		initial = *store_[sels[0]];
		original = initial.name;
		if (copy) initial.name = UniqueName([this](std::string const& n) { return store_.GetStyle(n) != nullptr; }, original);
	}
	// The editor may stay open (Apply) and outlive this call: the state lives in the closure.
	auto edit_of = std::make_shared<std::string>(copy ? std::string() : original);
	run_editor(initial, [this, edit_of](AssStyle const& edited) {
		AssStyle *current = edit_of->empty() ? nullptr : store_.GetStyle(*edit_of);
		AssStyle *same = store_.GetStyle(edited.name);
		if (same && same != current) {
			warn(T("Style name conflict"), T("There is already a style with this name. Please choose another name."));
			return false;
		}
		if (current) { *current = edited; current->UpdateData(); }
		else {
			auto added = std::make_unique<AssStyle>(edited);
			added->UpdateData();
			store_.push_back(std::move(added));
		}
		*edit_of = edited.name;
		UpdateStorage();
		Select(storage_list_, {Q(edited.name)});
		return true;
	});
}

void StyleManagerDialog::EditCurrent(bool existing, bool copy) {
	AssStyle initial;
	std::string original;
	auto sels = Sel(current_list_);
	if (existing) {
		if (sels.size() != 1) return;
		AssStyle *src = Find(current_names_.at(sels[0]));
		if (!src) return;
		initial = *src;
		original = initial.name;
		if (copy) initial.name = UniqueName([this](std::string const& n) { return Find(n) != nullptr; }, original);
	}
	auto current_name = std::make_shared<std::string>(copy ? std::string() : original);
	run_editor(initial, [this, current_name](AssStyle const& edited) {
		if (AssStyle *same = Find(edited.name)) {
			if (current_name->empty() || QString::compare(Q(same->name), Q(*current_name), Qt::CaseInsensitive) != 0) {
				warn(T("Style name conflict"), T("There is already a style with this name. Please choose another name."));
				return false;
			}
		}
		bool rename_usage = false;
		if (!current_name->empty() && *current_name != edited.name && suble::StyleIsUsed(doc_, *current_name)) {
			int answer = ask_rename(T("Update script?"), T("Do you want to change all instances of this style in the script to this new name?"));
			if (answer == QMessageBox::Cancel) return false;
			rename_usage = answer == QMessageBox::Yes;
		}
		refreshing_ = true;
		auto result = suble::ApplyStyle(doc_, *current_name, edited, rename_usage);
		refreshing_ = false;
		if (result != suble::StyleApply::Ok) return false;
		*current_name = edited.name;   // a further Apply edits the stored style
		LoadCurrent();
		Select(current_list_, {Q(edited.name)});
		return true;
	});
}

void StyleManagerDialog::StorageDelete() {
	auto sels = Sel(storage_list_);
	if (sels.empty()) return;
	if (!Confirm(T("Confirm delete from storage"), DeletePrompt(static_cast<int>(sels.size())))) return;
	for (int i = static_cast<int>(sels.size()) - 1; i >= 0; --i) store_.Delete(sels[i]);
	UpdateStorage();
}

void StyleManagerDialog::CurrentDelete() {
	auto sels = Sel(current_list_);
	if (sels.empty()) return;
	if (!Confirm(T("Confirm delete from current"), DeletePrompt(static_cast<int>(sels.size())))) return;
	std::vector<std::string> names;
	for (int row : sels) names.push_back(current_names_.at(row));
	refreshing_ = true;
	suble::DeleteStyles(doc_, names);
	refreshing_ = false;
	LoadCurrent();
}

void StyleManagerDialog::CurrentImport() {
	QString path = pick_file();
	if (path.isEmpty()) return;
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly)) { warn(T("Error"), file.errorString()); return; }
	QByteArray bytes = file.readAll();
	std::string error;
	auto styles = suble::StylesOfFile(std::string(bytes.constData(), static_cast<size_t>(bytes.size())),
	                                  path.endsWith(".suble", Qt::CaseInsensitive), error);
	if (!error.empty() && styles.empty()) { warn(T("Error"), Q(error)); return; }
	if (styles.empty()) { warn(T("Error Importing Styles"), T("The selected file has no available styles.")); return; }
	QStringList names;
	for (auto const& s : styles) names << Q(s.name);
	QStringList picked = pick_styles(names);
	if (picked.isEmpty()) return;
	std::vector<AssStyle> put;
	for (auto const& name : picked) {
		if (Find(S(name)) &&
		    !Confirm(T("Style name collision"), T("There is already a style with the name \"%1\" in the current script. Overwrite?").arg(name)))
			continue;
		for (auto const& s : styles) if (Q(s.name) == name) { put.push_back(s); break; }
	}
	if (put.empty()) return;
	AssFile &edit = doc_.Edit();
	for (auto const& s : put) suble::PutStyle(edit, s);
	refreshing_ = true;
	doc_.Commit("style import", suble::DocumentChange::Kind::Styles);
	refreshing_ = false;
	LoadCurrent();
}

void StyleManagerDialog::Move(bool storage, int type) {
	QListWidget *list = storage ? static_cast<QListWidget *>(storage_list_) : current_list_;
	auto sels = Sel(list);
	if (sels.empty() && type != 4) return;
	int first = sels.empty() ? 0 : sels.front(), last = sels.empty() ? 0 : sels.back();

	auto apply = [&](auto &seq) {
		auto begin = seq.begin();
		switch (type) {
			case 0: if (first == 0) return false; std::rotate(begin + first - 1, begin + first, begin + last + 1); --first; --last; break;
			case 1: std::rotate(begin, begin + first, begin + last + 1); last -= first; first = 0; break;
			case 2: if (last + 1 == static_cast<int>(seq.size())) return false; std::rotate(begin + first, begin + last + 1, begin + last + 2); ++first; ++last; break;
			case 3: std::rotate(begin + first, begin + last + 1, seq.end()); first = static_cast<int>(seq.size()) - (last - first + 1); last = static_cast<int>(seq.size()) - 1; break;
			default: return false;
		}
		return true;
	};

	if (storage) {
		if (type == 4) {
			if (!Confirm(T("Sort styles"), T("Are you sure? This cannot be undone!"))) return;
			std::sort(store_.begin(), store_.end(), [](auto const& a, auto const& b) { return a->name < b->name; });
			first = last = 0;
		}
		else if (!apply(store_)) return;
		UpdateStorage();
	}
	else {
		std::vector<std::string> order = current_names_;
		if (type == 4) {
			std::sort(order.begin(), order.end());
			first = last = 0;
		}
		else if (!apply(order)) return;
		refreshing_ = true;
		suble::ReorderStyles(doc_, order);
		refreshing_ = false;
		LoadCurrent();
	}
	QSignalBlocker block(list);
	list->clearSelection();
	for (int i = first; i <= last && i < list->count(); ++i) list->item(i)->setSelected(true);
	UpdateButtons();
}

void StyleManagerDialog::ClipboardCopy(bool storage) {
	QListWidget *list = storage ? static_cast<QListWidget *>(storage_list_) : current_list_;
	QStringList lines;
	for (int row : Sel(list)) {
		AssStyle *s = storage ? store_[row] : Find(current_names_.at(row));
		if (!s) continue;
		s->UpdateData();
		lines << Q(s->GetEntryData());
	}
	QGuiApplication::clipboard()->setText(lines.join("\r\n"));
}

void StyleManagerDialog::ClipboardPaste(bool storage) {
	QStringList lines = QGuiApplication::clipboard()->text().split('\n');
	int failed = 0;
	std::vector<AssStyle> parsed;
	for (QString line : lines) {
		line = line.trimmed();
		if (line.isEmpty()) continue;
		try {
			AssStyle s(S(line));
			s.name = UniqueName([&](std::string const& n) {
				if (storage ? store_.GetStyle(n) != nullptr : Find(n) != nullptr) return true;
				for (auto const& p : parsed) if (p.name == n) return true;
				return false;
			}, s.name);
			parsed.push_back(s);
		}
		catch (...) { ++failed; }
	}
	if (storage) {
		for (auto const& s : parsed) store_.push_back(std::make_unique<AssStyle>(s));
		UpdateStorage();
		if (!parsed.empty()) Select(storage_list_, {Q(parsed.back().name)});
	}
	else {
		AssFile &edit = doc_.Edit();
		for (auto const& s : parsed) suble::PutStyle(edit, s);
		refreshing_ = true;
		doc_.Commit("style paste", suble::DocumentChange::Kind::Styles);
		refreshing_ = false;
		LoadCurrent();
	}
	if (failed) warn(T("Could not parse style"), T("Could not parse style"));
}

}
