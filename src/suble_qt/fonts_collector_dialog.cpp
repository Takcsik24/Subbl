#include "fonts_collector_dialog.h"

#include "icons.h"

#include "i18n.h"
#include "suble/document.h"

#include "ass_file.h"

#include <libaegisub/fs.h>

#include <QApplication>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QTextEdit>
#include <QVBoxLayout>

namespace suble_qt {

namespace {

const char *const kModes[] = {
	"Check fonts for availability",
	"Copy fonts to folder",
	"Copy fonts to subtitle file's folder",
	"Copy fonts to zipped archive",
	"Symlink fonts to folder",
};

QColor LogColour(int colour, QPalette const& palette) {
	// Aegisub: 1 green, 2 red, 3 orange; brighter on a dark theme so they stay readable
	const bool dark = palette.color(QPalette::Base).lightness() < 128;
	switch (colour) {
	case 1: return dark ? QColor(80, 220, 80) : QColor(0, 200, 0);
	case 2: return dark ? QColor(255, 110, 110) : QColor(200, 0, 0);
	case 3: return dark ? QColor(255, 170, 70) : QColor(200, 100, 0);
	default: return palette.color(QPalette::Text);
	}
}

}

FontsCollectorDialog::FontsCollectorDialog(suble::Document &doc, QString const& script_folder, QWidget *parent)
: QDialog(parent), doc_(doc), script_folder_(script_folder) {
	setWindowTitle(T("Fonts Collector"));
	setWindowIcon(Icon("font_collector_button"));   // as Aegisub's dialog_fonts_collector.cpp: SetIcons(GETICONS(font_collector_button))
	setObjectName("fontsCollector");

	auto *mode_box = new QGroupBox(T("Action"), this);
	auto *mode_lay = new QVBoxLayout(mode_box);
	const int count = sizeof(kModes) / sizeof(kModes[0]);
	for (int i = 0; i < count; ++i) {
#ifdef _WIN32
		if (i == 4) continue;   // Aegisub has no symlink mode on Windows
#endif
		modes_[i] = new QRadioButton(T(kModes[i]), mode_box);
		modes_[i]->setObjectName(QString("mode%1").arg(i));
		mode_lay->addWidget(modes_[i]);
	}
	if (script_folder_.isEmpty()) modes_[2]->setEnabled(false);
	int saved = QSettings().value("fonts_collector/action", 1).toInt();
	if (saved < 0 || saved >= count || !modes_[saved] || !modes_[saved]->isEnabled()) saved = 0;
	modes_[saved]->setChecked(true);

	auto *dest_box = new QGroupBox(T("Destination"), this);
	label_ = new QLabel(" ", dest_box);
	label_->setObjectName("destinationLabel");
	destination_ = new QLineEdit(QSettings().value("path/fonts_collector").toString(), dest_box);
	destination_->setObjectName("destination");
	browse_ = new QPushButton(T("&Browse..."), dest_box);
	browse_->setObjectName("browse");
	browse_->setAutoDefault(false);
	auto *dest_row = new QHBoxLayout;
	dest_row->addWidget(destination_, 1);
	dest_row->addWidget(browse_);
	auto *dest_lay = new QVBoxLayout(dest_box);
	dest_lay->addWidget(label_);
	dest_lay->addLayout(dest_row);

	auto *log_box = new QGroupBox(T("Log"), this);
	log_ = new QTextEdit(log_box);
	log_->setObjectName("collectorLog");
	log_->setReadOnly(true);
	log_->setMinimumSize(360, 180);
	auto *log_lay = new QVBoxLayout(log_box);
	log_lay->addWidget(log_);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	start_ = buttons->button(QDialogButtonBox::Ok);
	start_->setText(T("&Start!"));
	start_->setObjectName("start");
	buttons->button(QDialogButtonBox::Cancel)->setText(T("Close"));
	buttons->button(QDialogButtonBox::Cancel)->setAutoDefault(false);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(start_, &QPushButton::clicked, this, [this] { Start(); });

	auto *main = new QVBoxLayout(this);
	main->addWidget(mode_box);
	main->addWidget(dest_box);
	main->addWidget(log_box, 1);
	main->addWidget(buttons);
	resize(560, 480);

	pick_destination = [this](bool folder) {
		if (folder)
			return QFileDialog::getExistingDirectory(this, T("Select folder to save fonts on"), destination_->text());
		return QFileDialog::getSaveFileName(this, T("Select archive file name"), destination_->text(),
		                                    T("Zip Archives") + " (*.zip)");
	};
	warn = [this](QString const& text) { QMessageBox::warning(this, T("Error"), text); };

	connect(browse_, &QPushButton::clicked, this, [this] {
		const QString picked = pick_destination(Mode() != suble::FontCollectMode::CopyToZip);
		if (!picked.isEmpty()) destination_->setText(picked);
	});
	for (auto *button : modes_)
		if (button) connect(button, &QRadioButton::toggled, this, [this](bool) { UpdateControls(); });

	UpdateControls();
}

suble::FontCollectMode FontsCollectorDialog::Mode() const {
	for (int i = 0; i < 5; ++i)
		if (modes_[i] && modes_[i]->isChecked()) return static_cast<suble::FontCollectMode>(i);
	return suble::FontCollectMode::CheckOnly;
}

void FontsCollectorDialog::UpdateControls() {
	// Aegisub shows the destination only where it is needed
	const auto mode = Mode();
	const bool folder = mode == suble::FontCollectMode::CopyToFolder ||
	                    mode == suble::FontCollectMode::SymlinkToFolder;
	const bool zip = mode == suble::FontCollectMode::CopyToZip;
	destination_->setEnabled(folder || zip);
	browse_->setEnabled(folder || zip);
	label_->setText(zip ? T("Enter the name of the destination zip file:")
	                    : folder ? T("Choose the folder where the fonts will be collected to. It will be created if "
	                                 "it doesn't exist.")
	                             : " ");
	label_->setWordWrap(true);
}

void FontsCollectorDialog::Append(QString const& text, int colour) {
	QTextCharFormat format;
	format.setForeground(LogColour(colour, log_->palette()));
	QTextCursor cursor(log_->document());
	cursor.movePosition(QTextCursor::End);
	cursor.insertText(text, format);
	log_->ensureCursorVisible();
}

void FontsCollectorDialog::Start() {
	log_->clear();
	const auto mode = Mode();
	QString destination = destination_->text();
	if (mode == suble::FontCollectMode::CopyToScriptFolder) destination = script_folder_;

	if (mode != suble::FontCollectMode::CheckOnly) {
		if (destination.isEmpty()) {
			warn(mode == suble::FontCollectMode::CopyToZip ? T("Invalid path for .zip file.")
			                                               : T("Invalid destination."));
			return;
		}
		if (mode == suble::FontCollectMode::CopyToZip) {
			if (QFileInfo(destination).isDir()) { warn(T("Invalid path for .zip file.")); return; }
		}
		else if (QFileInfo::exists(destination) && !QFileInfo(destination).isDir()) {
			warn(T("Invalid destination."));
			return;
		}
		if (mode == suble::FontCollectMode::CopyToFolder || mode == suble::FontCollectMode::SymlinkToFolder)
			QSettings().setValue("path/fonts_collector", destination);
	}
	QSettings().setValue("fonts_collector/action", static_cast<int>(mode));

	start_->setEnabled(false);
	Append(T("Collecting font data from system. This might take a while, depending on the number of fonts "
	         "installed. Results are cached and subsequent executions will be faster...\n"), 0);
	QApplication::processEvents();
	suble::CollectFonts(doc_.Ass(), mode, agi::fs::path(destination.toStdString()),
	                    [this](std::string const& text, int colour) {
		Append(QString::fromStdString(text), colour);
		QApplication::processEvents();
	});
	start_->setEnabled(true);
}

QString FontsCollectorDialog::Run() {
	Start();
	return log_->toPlainText();
}

}
