// About Suble (Aegisub dialog_about.cpp): the version, what Suble is, and the credits of the projects it uses.
#pragma once
#include <QDialog>
#include <QString>

class QLabel;
class QPlainTextEdit;

namespace suble_qt {

class AboutDialog : public QDialog {
public:
	explicit AboutDialog(QWidget *parent = nullptr);
	QPlainTextEdit *text() const { return text_; }
	QLabel *picture() const { return picture_; }
	/// The whole text of the dialog.
	static QString AboutText();
	/// "Suble <version>", the version of this build.
	static QString VersionLine();

private:
	QPlainTextEdit *text_ = nullptr;
	QLabel *picture_ = nullptr;
};

}
