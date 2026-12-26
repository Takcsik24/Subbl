#include "paths.h"

#include "options.h"

#include <libaegisub/path.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace suble_qt::paths {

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

/// Where an installed copy keeps its data, set when it is built; nothing where there is no such place.
QString InstalledDataFolder() {
#if defined(__APPLE__)
	// the app bundle's SharedSupport, as Aegisub's ?data there (GetBundleSharedSupportDirectory)
	return QDir::cleanPath(ProgramFolder() + QStringLiteral("/../SharedSupport"));
#elif defined(SUBLE_P_DATA)
	// share/suble beside the program's bin folder first, so that a copy moved or mounted elsewhere
	// (the AppImage, mounted at a new path each run) finds its own data; for an ordinary install
	// that is the same folder as the one it was built for
	const QString beside = QDir::cleanPath(ProgramFolder() + QStringLiteral("/../share/suble"));
	if (QFileInfo(beside).isDir()) return beside;
	return QStringLiteral(SUBLE_P_DATA);
#else
	return {};
#endif
}

}

QString DataFolder(QString const& program, QString const& installed) {
	if (!installed.isEmpty() && QFileInfo(installed).isDir()) return installed;
	return program;
}

bool Portable() { return PortableFlag(); }

void Init() {
	Started() = true;
	if (!config::path) config::path = new agi::Path;

	const QString program = ProgramFolder();
	const QString data = DataFolder(program, InstalledDataFolder());
	const bool installed = data != program;
	config::path->SetToken("?data", agi::fs::path(data.toStdString()));

	// Aegisub treats a copy that carries its own config file as portable (main.cpp reads ?data/config.json);
	// Suble's config file is config.ini, beside the program. portable.txt forces it without one.
	PortableFlag() = !installed &&
	                 (QFileInfo::exists(program + "/config.ini") || QFileInfo::exists(program + "/portable.txt"));

	QString user = Override();
	if (user.isEmpty())
		user = PortableFlag() ? data : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	config::path->SetUserDir(agi::fs::path(user.toStdString()));
	// Aegisub's ?dictionary: the dictionaries that ship with the program, or on an installed Linux copy the
	// system's own (libaegisub/unix/path.cpp)
#if !defined(__APPLE__)
	if (installed) config::path->SetToken("?dictionary", agi::fs::path("/usr/share/hunspell"));
	else
#endif
		config::path->SetToken("?dictionary", config::path->Decode("?data/dictionaries"));

	if (PortableFlag()) {
		// The settings live beside the program, in the config.ini that marks the copy portable, exactly
		// where Aegisub's portable copy keeps config.json. Qt builds the file name as
		// <path>/<organization>/<application>.ini, so pointing it at the folder above the program's own
		// and naming the organization after that folder lands the file beside the program. Nothing else
		// in Suble reads the organization or the application name.
		QSettings::setDefaultFormat(QSettings::IniFormat);
		QDir folder(data);
		const QString own_name = folder.dirName();
		if (!own_name.isEmpty() && folder.cdUp()) {
			QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, folder.absolutePath());
			QCoreApplication::setOrganizationName(own_name);
			QCoreApplication::setApplicationName(QStringLiteral("config"));
		}
		else {
			// a program folder with no name of its own (a drive root): keep Qt's own layout below it
			QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, data);
		}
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

namespace {
/// Aegisub option "Path/Dictionary": the person's own dictionary folder, tokens allowed.
QString DictionaryOption() {
	const QString set = QSettings().value("path/dictionary").toString().trimmed();
	return set.isEmpty() ? QStringLiteral("?user/dictionaries") : set;
}
}

std::vector<agi::fs::path> DictionaryFolders() {
	std::vector<agi::fs::path> folders;
	folders.push_back(Decode(DictionaryOption()));
	const agi::fs::path shipped = Decode("?dictionary");
	if (shipped != folders.front()) folders.push_back(shipped);
	return folders;
}

agi::fs::path UserDictionaryFolder() { return Decode(DictionaryOption()); }

QString AutosaveFolder() { return DecodeString("?user/autosave"); }

}
