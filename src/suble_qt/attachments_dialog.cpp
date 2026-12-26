#include "attachments_dialog.h"

#include "icons.h"

#include "i18n.h"
#include "suble/attachments.h"
#include "suble/document.h"

#include "ass_attachment.h"
#include "ass_file.h"

#include <libaegisub/fs.h>

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace suble_qt {

namespace {

QString Q(std::string const& s) { return QString::fromStdString(s); }

QString FontFilter() { return T("Font Files") + " (*.ttf)"; }
QString GraphicsFilter() { return T("Graphic Files") + " (*.bmp *.gif *.jpg *.ico *.wmf)"; }

}

AttachmentsDialog::AttachmentsDialog(suble::Document &doc, QWidget *parent) : QDialog(parent), doc_(doc) {
	setWindowTitle(T("Attachment List"));
	setWindowIcon(Icon("attach_button"));   // as Aegisub's dialog_attachments.cpp: SetIcons(GETICONS(attach_button))
	setObjectName("attachments");

	list_ = new QTreeWidget(this);
	list_->setObjectName("attachmentList");
	list_->setRootIsDecorated(false);
	list_->setSelectionMode(QAbstractItemView::ExtendedSelection);
	list_->setHeaderLabels({T("Attachment name"), T("Size"), T("Group")});
	list_->setMinimumSize(360, 160);
	list_->header()->resizeSection(0, 240);

	auto add = [this](QString const& label, QString const& name) {
		auto *b = new QPushButton(label, this);
		b->setObjectName(name);
		b->setAutoDefault(false);
		return b;
	};
	attach_font_ = add(T("Attach &Font"), "attachFont");
	attach_graphics_ = add(T("Attach &Graphics"), "attachGraphics");
	extract_ = add(T("E&xtract"), "extract");
	delete_ = add(T("&Delete"), "delete");
	auto *close = add(T("&Close"), "close");

	auto *row = new QHBoxLayout;
	for (auto *b : {attach_font_, attach_graphics_, extract_, delete_, close}) row->addWidget(b, 1);
	auto *main = new QVBoxLayout(this);
	main->addWidget(list_, 1);
	main->addLayout(row);

	pick_files = [this](bool fonts) {
		return QFileDialog::getOpenFileNames(this, T("Choose file to be attached"),
			QSettings().value("path/fonts_collector").toString(), fonts ? FontFilter() : GraphicsFilter());
	};
	pick_directory = [this] {
		return QFileDialog::getExistingDirectory(this, T("Select the path to save the files to:"),
			QSettings().value("path/fonts_collector").toString());
	};
	pick_save_path = [this](QString const& suggested) {
		QSettings settings;
		const QString folder = settings.value("path/fonts_collector").toString();
		QString path = QFileDialog::getSaveFileName(this, T("Select the path to save the file to:"),
			folder.isEmpty() ? suggested : folder + "/" + suggested,
			T("All Supported Formats") + " (*.bmp *.gif *.jpg *.ico *.ttf *.wmf);;" + FontFilter() + ";;" +
			GraphicsFilter());
		return path;
	};
	confirm = [this](QString const& text) {
		return QMessageBox::question(this, T("Replace existing file?"), text,
		                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
	};
	warn = [this](QString const& text) { QMessageBox::warning(this, T("Attachment not extracted"), text); };

	connect(attach_font_, &QPushButton::clicked, this, [this] { AttachFont(); });
	connect(attach_graphics_, &QPushButton::clicked, this, [this] { AttachGraphics(); });
	connect(extract_, &QPushButton::clicked, this, [this] { Extract(); });
	connect(delete_, &QPushButton::clicked, this, [this] { DeleteSelected(); });
	connect(close, &QPushButton::clicked, this, &QDialog::reject);
	connect(list_, &QTreeWidget::itemSelectionChanged, this, [this] { UpdateButtons(); });

	UpdateList();
}

std::vector<int> AttachmentsDialog::Selected() const {
	std::vector<int> rows;
	for (auto *item : list_->selectedItems()) rows.push_back(list_->indexOfTopLevelItem(item));
	std::sort(rows.begin(), rows.end());
	return rows;
}

void AttachmentsDialog::UpdateList() {
	list_->clear();
	for (auto const& attach : suble::Attachments(doc_.Ass()))
		new QTreeWidgetItem(list_, {Q(attach.name), Q(suble::PrettySize(attach.size)), Q(attach.group)});
	UpdateButtons();
}

void AttachmentsDialog::UpdateButtons() {
	const bool any = !list_->selectedItems().isEmpty();
	extract_->setEnabled(any);
	delete_->setEnabled(any);
}

void AttachmentsDialog::Attach(bool fonts) {
	QStringList files = pick_files(fonts);
	if (files.isEmpty()) return;
	std::vector<agi::fs::path> paths;
	for (auto const& file : files) paths.emplace_back(file.toStdString());
	suble::AttachFiles(doc_, paths, fonts);
	UpdateList();
}

void AttachmentsDialog::Extract() {
	auto rows = Selected();
	if (rows.empty()) return;
	AssFile const& ass = doc_.Ass();

	if (rows.size() == 1) {
		// one attachment: the person picks the file to write
		std::string name = ass.Attachments[rows[0]].GetFileName();
		if (!suble::IsSafeAttachmentFilename(name)) name = "attachment";
		const QString path = pick_save_path(Q(name));
		if (path.isEmpty()) return;
		suble::ExtractAttachment(ass, rows[0], agi::fs::path(path.toStdString()));
		return;
	}

	const QString folder = pick_directory();
	if (folder.isEmpty()) return;
	for (int row : rows) {
		auto destination = suble::AttachmentDestination(ass, row, agi::fs::path(folder.toStdString()));
		if (destination.empty()) {
			warn(T("The attachment \"%1\" was not extracted because its filename is unsafe.")
			     .arg(Q(ass.Attachments[row].GetFileName(true))));
			continue;
		}
		if (agi::fs::Exists(destination) &&
		    !confirm(T("The file \"%1\" already exists. Do you want to replace it?").arg(Q(destination.string()))))
			continue;
		suble::ExtractAttachment(ass, row, destination);
	}
}

void AttachmentsDialog::DeleteSelected() {
	auto rows = Selected();
	if (rows.empty()) return;
	suble::DeleteAttachments(doc_, rows);
	UpdateList();
}

}
