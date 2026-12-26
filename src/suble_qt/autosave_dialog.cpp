#include "autosave_dialog.h"

#include "icons.h"

#include "i18n.h"
#include "paths.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <algorithm>

namespace suble_qt {

namespace {

QString &DirectoryOverride() {
	static QString directory;
	return directory;
}

constexpr const char *kDateFormat = "yyyy-MM-dd-HH-mm-ss";

}

QString Autosave::Directory() {
	if (!DirectoryOverride().isEmpty()) return DirectoryOverride();
	// Aegisub's "Path/Auto/Save", which is ?user/autosave. The option may hold path tokens.
	const QString saved = QSettings().value("path/autosave").toString().trimmed();
	return saved.isEmpty() ? paths::AutosaveFolder() : paths::DecodeString(saved);
}

void Autosave::SetDirectory(QString const& directory) { DirectoryOverride() = directory; }

int Autosave::Seconds() { return QSettings().value("autosave/seconds", kDefaultSeconds).toInt(); }
void Autosave::SetSeconds(int seconds) { QSettings().setValue("autosave/seconds", seconds); }

QString Autosave::PathFor(QString const& name, QDateTime const& when) {
	return Directory() + "/" + name + "." + when.toString(kDateFormat) + kSuffix;
}

AutosaveDialog::AutosaveDialog(QWidget *parent) : QDialog(parent) {
	setWindowTitle(T("Open autosave file"));
	setWindowIcon(Icon("open_toolbutton"));   // as Aegisub's dialog_autosave.cpp: SetIcons(GETICONS(open_toolbutton))
	setObjectName("autosave");

	auto *files_box = new QGroupBox(T("Files"), this);
	files_ = new QListWidget(files_box);
	files_->setObjectName("autosaveFiles");
	auto *files_lay = new QVBoxLayout(files_box);
	files_lay->addWidget(files_);

	auto *versions_box = new QGroupBox(T("Versions"), this);
	versions_ = new QListWidget(versions_box);
	versions_->setObjectName("autosaveVersions");
	auto *versions_lay = new QVBoxLayout(versions_box);
	versions_lay->addWidget(versions_);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Open | QDialogButtonBox::Cancel, this);
	open_ = buttons->button(QDialogButtonBox::Open);
	open_->setObjectName("autosaveOpen");
	open_->setText(T("Open"));
	open_->setAutoDefault(false);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *boxes = new QHBoxLayout;
	boxes->addWidget(files_box, 1);
	boxes->addWidget(versions_box, 1);
	auto *main = new QVBoxLayout(this);
	main->addLayout(boxes, 1);
	main->addWidget(buttons);
	resize(640, 320);

	connect(files_, &QListWidget::currentRowChanged, this, [this](int) { SelectFile(); });
	connect(versions_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) { accept(); });

	Populate();
}

void AutosaveDialog::Populate() {
	QDir dir(Autosave::Directory());
	const QString suffix = Autosave::kSuffix;
	for (QFileInfo const& info : dir.entryInfoList({"*" + suffix}, QDir::Files)) {
		// "<name>.<date>.AUTOSAVE.suble"; a name without a readable date keeps the whole stem
		QString stem = info.fileName().left(info.fileName().size() - suffix.size());
		QString name = stem, date_text = stem.section('.', -1);
		QDateTime date = QDateTime::fromString(date_text, kDateFormat);
		if (date.isValid()) name = stem.left(stem.size() - date_text.size() - 1);
		else date = info.lastModified();
		if (name.isEmpty()) name = stem;

		auto found = std::find_if(files_list_.begin(), files_list_.end(),
		                          [&](File const& f) { return f.name == name; });
		if (found == files_list_.end()) {
			files_list_.push_back(File{name, {}});
			found = files_list_.end() - 1;
		}
		found->versions.push_back(Version{info.absoluteFilePath(), date});
	}

	for (File &file : files_list_)
		std::sort(file.versions.begin(), file.versions.end(),
		          [](Version const& a, Version const& b) { return a.date > b.date; });
	std::sort(files_list_.begin(), files_list_.end(), [](File const& a, File const& b) {
		return a.versions.first().date > b.versions.first().date;
	});

	for (File const& file : files_list_) files_->addItem(file.name);
	if (files_list_.isEmpty())
		open_->setEnabled(false);
	else
		files_->setCurrentRow(0);
}

void AutosaveDialog::SelectFile() {
	versions_->clear();
	const int file = files_->currentRow();
	if (file < 0 || file >= files_list_.size()) return;
	for (Version const& version : files_list_[file].versions)
		versions_->addItem(version.date.toString(Qt::TextDate));
	versions_->setCurrentRow(0);
}

QString AutosaveDialog::ChosenFile() const {
	const int file = files_->currentRow(), version = versions_->currentRow();
	if (file < 0 || file >= files_list_.size()) return {};
	if (version < 0 || version >= files_list_[file].versions.size()) return {};
	return files_list_[file].versions[version].path;
}

}
