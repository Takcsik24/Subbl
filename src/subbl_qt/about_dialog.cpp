#include "about_dialog.h"

#include "i18n.h"

#include "version.h"

#include <QDialogButtonBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtGlobal>

extern "C" {
#include <ass/ass.h>
}

namespace subbl_qt {

QString AboutDialog::VersionLine() {
	return QString("Subbl (Aegisub %1)").arg(GetAegisubShortVersionString());
}

QString AboutDialog::AboutText() {
	// Aegisub's About lists the version, the copyright and the projects it borrows from; Subbl keeps Aegisub's
	// credits, because it is a fork of Aegisub, and adds its own.
	QString about = VersionLine() + ".\n"
		+ T("A comic, manga and webtoon editor built on Aegisub.") + "\n\n"
		"Subbl is a fork of Aegisub.\n"
		"Aegisub: Copyright (c) 2005-2026 Rodrigo Braz Monteiro, Niels Martin Hansen, Thomas Goyne et al.\n"
		"Both are free software under the 3-clause BSD licence.\n\n"
		+ T("Subbl includes portions from the following other projects:") + "\n"
		"    Qt - Copyright (c) The Qt Company Ltd. and other contributors;\n"
		"    libass - Copyright (c) Evgeniy Stepanov, Grigori Goronzy;\n"
		"    Boost - Copyright (c) Beman Dawes, David Abrahams et al;\n"
		"    ICU - Copyright (c) International Business Machines Corp.;\n"
		"    Freetype - Copyright (c) David Turner, Robert Wilhelm, Werner Lemberg;\n"
		"    Fontconfig - Copyright (c) Keith Packard et al;\n"
		"    LuaJIT - Copyright (c) Mike Pall;\n"
#ifdef SUBBL_HUNSPELL
		"    Hunspell - Copyright (c) Kevin Hendricks;\n"   // as Aegisub's, which has it #ifdef WITH_HUNSPELL
#endif
		"    zlib - Copyright (c) Jean-loup Gailly, Mark Adler.\n\n"
		+ T("Subbl's source code:") + " https://github.com/Takcsik24/Subbl\n\n"
		+ QString("Built with Qt %1, running on Qt %2, libass %3.\n")
		      .arg(QT_VERSION_STR, qVersion(), QString::number(ass_library_version(), 16))
		+ QString("Built on %1.\n").arg(__DATE__);   // Aegisub shows its build time only in credited builds
	about.replace("(c)", QString(QChar(0xA9)));
	return about;
}

AboutDialog::AboutDialog(QWidget *parent) : QDialog(parent) {
	setWindowTitle(T("About Subbl"));
	setObjectName("aboutDialog");
	text_ = new QPlainTextEdit(AboutText(), this);
	text_->setObjectName("aboutText");
	text_->setReadOnly(true);
	text_->setMinimumSize(560, 360);
	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	auto *lay = new QVBoxLayout(this);
	lay->addWidget(text_);
	lay->addWidget(buttons);
}

}
