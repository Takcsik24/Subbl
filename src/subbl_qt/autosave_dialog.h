// Open autosave file (Aegisub dialog_autosave.cpp): the saved copies, newest first.
#pragma once
#include <QDateTime>
#include <QDialog>
#include <QString>
#include <QVector>

class QListWidget;
class QPushButton;

namespace subbl_qt {

/// Where the copies are written and how they are named (Aegisub "Path/Auto/Save").
class Autosave {
public:
	/// The folder of the saved copies; it is made when the first copy is written.
	static QString Directory();
	static void SetDirectory(QString const& directory);   ///< the tests use their own folder
	/// How often a copy is written, in seconds; 0 turns it off. Aegisub's default is 60.
	static int Seconds();
	static void SetSeconds(int seconds);
	/// "<name>.<date>.AUTOSAVE.subbl" in the folder, as Aegisub names its copies.
	static QString PathFor(QString const& name, QDateTime const& when);

	static constexpr const char *kSuffix = ".AUTOSAVE.subbl";
	static constexpr int kDefaultSeconds = 60;
};

class AutosaveDialog : public QDialog {
public:
	explicit AutosaveDialog(QWidget *parent = nullptr);

	/// The copy the person picked, empty when none.
	QString ChosenFile() const;
	QListWidget *fileList() const { return files_; }
	QListWidget *versionList() const { return versions_; }
	QPushButton *openButton() const { return open_; }

private:
	struct Version { QString path; QDateTime date; };
	struct File { QString name; QVector<Version> versions; };

	void Populate();
	void SelectFile();

	QVector<File> files_list_;
	QListWidget *files_ = nullptr, *versions_ = nullptr;
	QPushButton *open_ = nullptr;
};

}
