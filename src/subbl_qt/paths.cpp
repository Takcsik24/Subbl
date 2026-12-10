#include "paths.h"

#include "options.h"

#include <libaegisub/path.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace subbl_qt::paths {

namespace {

QString &Override() {
	static QString folder;
	return folder;
}

bool &Started() {
	static bool started = false;
	return started;
}

bool &PortableFlag() {
	static bool portable = false;
	return portable;
}

QString ProgramFolder() { return QCoreApplication::applicationDirPath(); }

}

bool Portable() { return PortableFlag(); }

void Init() {
	Started() = true;
	if (!config::path) config::path = new agi::Path;

	const QString data = ProgramFolder();
	config::path->SetToken("?data", agi::fs::path(data.toStdString()));

	// Aegisub treats an install that carries its own config as portable; Subbl looks for the same thing
	PortableFlag() = QFileInfo::exists(data + "/portable.txt") || QFileInfo::exists(data + "/config.ini");

	QString user = Override();
	if (user.isEmpty())
		user = PortableFlag() ? data : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	config::path->SetUserDir(agi::fs::path(user.toStdString()));
	config::path->SetToken("?dictionary", config::path->Decode("?data/dictionaries"));

	if (PortableFlag()) {
		// the settings live beside the program, so a copied folder carries everything with it
		QSettings::setDefaultFormat(QSettings::IniFormat);
		QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, data);
	}
}

void SetUserFolderOverride(QString const& folder) {
	Override() = folder;
	Init();
}

agi::fs::path Decode(QString const& path) {
	// the tokens are set up on the first use, in case the program has not done it yet
	if (!Started() || !config::path) Init();
	return config::path->Decode(path.toStdString());
}

QString DecodeString(QString const& path) { return QString::fromStdString(Decode(path).string()); }

std::vector<agi::fs::path> DictionaryFolders() {
	std::vector<agi::fs::path> folders;
	folders.push_back(Decode("?user/dictionaries"));
	const agi::fs::path shipped = Decode("?dictionary");
	if (shipped != folders.front()) folders.push_back(shipped);
	return folders;
}

agi::fs::path UserDictionaryFolder() { return Decode("?user/dictionaries"); }

QString AutosaveFolder() { return DecodeString("?state/autosave"); }

}
