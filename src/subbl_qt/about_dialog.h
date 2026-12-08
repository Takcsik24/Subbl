// About Subbl (Aegisub dialog_about.cpp): the version, what Subbl is, and the credits of the projects it uses.
#pragma once
#include <QDialog>
#include <QString>

class QPlainTextEdit;

namespace subbl_qt {

class AboutDialog : public QDialog {
public:
	explicit AboutDialog(QWidget *parent = nullptr);
	QPlainTextEdit *text() const { return text_; }
	/// The whole text of the dialog.
	static QString AboutText();
	/// "Subbl <version>", the version of this build.
	static QString VersionLine();

private:
	QPlainTextEdit *text_ = nullptr;
};

}
