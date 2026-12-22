#include "dictionary_dialog.h"

#include "i18n.h"
#include "paths.h"
#include "spellcheck_service.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace subbl_qt {

namespace {

QString CatalogPath() {
	auto folders = spell::DictionaryFolders();
	// the catalogue ships with Subbl, which on an installed Linux copy is not where the dictionaries are
	folders.push_back(paths::Decode("?data/dictionaries"));
	for (auto const& folder : folders) {
		const QString path = QString::fromStdString(folder.string()) + "/catalog.json";
		if (QFileInfo::exists(path)) return path;
	}
	return {};
}

QJsonObject Catalog() {
	const QString path = CatalogPath();
	if (path.isEmpty()) return {};
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly)) return {};
	return QJsonDocument::fromJson(file.readAll()).object();
}

}

QString DictionaryDialog::RawBase() {
	const QString raw = Catalog().value("raw").toString();
	return raw.isEmpty() ? QString("https://raw.githubusercontent.com/LibreOffice/dictionaries/master/") : raw;
}

QVector<DictionaryDialog::Entry> DictionaryDialog::ReadCatalog() {
	QVector<Entry> entries;
	for (QJsonValue const& value : Catalog().value("dictionaries").toArray()) {
		QJsonObject const object = value.toObject();
		Entry entry;
		entry.code = object.value("code").toString();
		entry.aff = object.value("aff").toString();
		entry.dic = object.value("dic").toString();
		if (!entry.code.isEmpty()) entries.push_back(entry);
	}
	const QStringList installed = spell::Languages();
	for (Entry &entry : entries) entry.installed = installed.contains(entry.code);
	return entries;
}

DictionaryDialog::DictionaryDialog(QWidget *parent) : QDialog(parent) {
	setWindowTitle(T("Dictionaries"));
	setObjectName("dictionaries");

	filter_ = new QLineEdit(this);
	filter_->setObjectName("dictionaryFilter");
	filter_->setPlaceholderText(T("Search"));
	list_ = new QTreeWidget(this);
	list_->setObjectName("dictionaryList");
	list_->setRootIsDecorated(false);
	list_->setSelectionMode(QAbstractItemView::ExtendedSelection);
	list_->setHeaderLabels({T("Language"), T("Code"), T("Installed")});
	list_->header()->resizeSection(0, 240);
	list_->setMinimumSize(420, 240);
	status_ = new QLabel(this);
	status_->setObjectName("dictionaryStatus");
	status_->setWordWrap(true);

	download_ = new QPushButton(T("&Download / Update"), this);
	download_->setObjectName("download");
	download_->setAutoDefault(false);
	download_->setEnabled(false);
	remove_ = new QPushButton(T("&Remove"), this);
	remove_->setObjectName("removeDictionary");
	remove_->setAutoDefault(false);
	remove_->setEnabled(false);
	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *row = new QHBoxLayout;
	row->addWidget(download_);
	row->addWidget(remove_);
	row->addStretch(1);
	row->addWidget(buttons);
	auto *main = new QVBoxLayout(this);
	main->addWidget(new QLabel(T("Dictionaries from the LibreOffice collection. The ones you download are "
	                             "kept in your own folder."), this));
	main->addWidget(filter_);
	main->addWidget(list_, 1);
	main->addWidget(status_);
	main->addLayout(row);
	resize(560, 420);

	fetch = [](QString const& url, QString *error) {
		// one file at a time, with the dialog waiting for it
		QNetworkAccessManager manager;
		QNetworkRequest request{QUrl(url)};
		request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
		QEventLoop loop;
		QNetworkReply *reply = manager.get(request);
		QTimer timeout;
		timeout.setSingleShot(true);
		QObject::connect(&timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
		QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
		timeout.start(30000);
		loop.exec();
		QByteArray data;
		if (reply->error() != QNetworkReply::NoError) {
			if (error) *error = reply->errorString();
		}
		else
			data = reply->readAll();
		reply->deleteLater();
		return data;
	};

	connect(list_, &QTreeWidget::itemSelectionChanged, this, [this] { UpdateButtons(); });
	connect(filter_, &QLineEdit::textChanged, this, [this](QString const&) { Fill(); });
	connect(download_, &QPushButton::clicked, this, [this] { DownloadSelected(); });
	connect(remove_, &QPushButton::clicked, this, [this] { RemoveSelected(); });
	confirm = [this](QString const& text) {
		return QMessageBox::question(this, T("Dictionaries"), text,
		                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
	};

	entries_ = ReadCatalog();
	Fill();
	if (entries_.isEmpty())
		status_->setText(T("The list of dictionaries is missing; Subbl could not find catalog.json."));
}

void DictionaryDialog::Fill() {
	const QString filter = filter_->text().trimmed();
	list_->clear();
	for (Entry const& entry : entries_) {
		const QString name = QLocale(entry.code).nativeLanguageName();
		if (!filter.isEmpty() && !entry.code.contains(filter, Qt::CaseInsensitive) &&
		    !name.contains(filter, Qt::CaseInsensitive))
			continue;
		auto *item = new QTreeWidgetItem(list_, {name.isEmpty() ? entry.code : name, entry.code,
		                                         entry.installed ? T("yes") : QString()});
		item->setData(0, Qt::UserRole, entry.code);
	}
	UpdateButtons();
}

void DictionaryDialog::UpdateButtons() {
	const auto picked = list_->selectedItems();
	download_->setEnabled(!picked.isEmpty());
	// only what is in the person's own folder can be removed
	const QString user = QString::fromStdString(spell::UserDictionaryFolder().string());
	bool removable = false;
	for (QTreeWidgetItem *item : picked) {
		const QString code = item->data(0, Qt::UserRole).toString();
		if (QFileInfo::exists(user + "/" + code + ".dic")) { removable = true; break; }
	}
	remove_->setEnabled(removable);
}

int DictionaryDialog::RemoveSelected() {
	const QString user = QString::fromStdString(spell::UserDictionaryFolder().string());
	QStringList codes, kept;
	for (QTreeWidgetItem *item : list_->selectedItems()) {
		const QString code = item->data(0, Qt::UserRole).toString();
		if (QFileInfo::exists(user + "/" + code + ".dic")) codes << code;
		else kept << code;
	}
	if (codes.isEmpty()) {
		status_->setText(T("Those dictionaries ship with Subbl, so they cannot be removed."));
		return 0;
	}
	if (!confirm(T("Remove %1 from your folder?").arg(codes.join(", ")))) return 0;

	int removed = 0;
	for (QString const& code : codes) {
		bool gone = QFile::remove(user + "/" + code + ".aff");
		gone = QFile::remove(user + "/" + code + ".dic") || gone;
		if (gone) ++removed;
	}
	spell::Reload();
	entries_ = ReadCatalog();
	Fill();
	QString text = removed == 1 ? T("One dictionary was removed.")
	                            : T("%1 dictionaries were removed.").arg(removed);
	if (!kept.isEmpty()) text += " " + T("%1 ships with Subbl and stays.").arg(kept.join(", "));
	status_->setText(text);
	return removed;
}

int DictionaryDialog::DownloadSelected() {
	const QString folder = QString::fromStdString(spell::UserDictionaryFolder().string());
	QDir().mkpath(folder);
	int written = 0;
	QStringList failed;

	for (QTreeWidgetItem *item : list_->selectedItems()) {
		const QString code = item->data(0, Qt::UserRole).toString();
		auto found = std::find_if(entries_.begin(), entries_.end(),
		                          [&](Entry const& e) { return e.code == code; });
		if (found == entries_.end()) continue;

		status_->setText(T("Downloading %1...").arg(code));
		QCoreApplication::processEvents();
		QString error;
		const QByteArray aff = fetch(RawBase() + found->aff, &error);
		const QByteArray dic = error.isEmpty() ? fetch(RawBase() + found->dic, &error) : QByteArray();
		if (aff.isEmpty() || dic.isEmpty()) {
			failed << QString("%1 (%2)").arg(code, error.isEmpty() ? T("empty file") : error);
			continue;
		}
		auto write = [&](QString const& name, QByteArray const& data) {
			QFile file(folder + "/" + name);
			if (!file.open(QIODevice::WriteOnly)) return false;
			return file.write(data) == data.size();
		};
		if (!write(code + ".aff", aff) || !write(code + ".dic", dic)) {
			failed << QString("%1 (%2)").arg(code, T("could not be written"));
			continue;
		}
		found->installed = true;
		++written;
	}

	spell::Reload();
	entries_ = ReadCatalog();
	Fill();
	if (failed.isEmpty())
		status_->setText(written == 1 ? T("One dictionary is ready to use.")
		                              : T("%1 dictionaries are ready to use.").arg(written));
	else
		status_->setText(T("Could not download: %1").arg(failed.join(", ")));
	return written;
}

}
