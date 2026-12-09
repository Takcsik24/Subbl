#include "spellcheck_service.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>

namespace subbl_qt::spell {

namespace {

QString &FolderOverride() {
	static QString folder;
	return folder;
}

std::unique_ptr<subbl::SpellChecker> &Current() {
	static std::unique_ptr<subbl::SpellChecker> checker;
	return checker;
}

bool &Opened() {
	static bool opened = false;
	return opened;
}

/// Aegisub falls back to English; Subbl ships the American English dictionary, so that is the default.
QString PickDefault(QStringList const& languages) {
	for (QString const& wanted : {QString("en_US"), QString("en")})
		if (languages.contains(wanted)) return wanted;
	return languages.isEmpty() ? QString() : languages.first();
}

}

std::vector<agi::fs::path> DictionaryFolders() {
	std::vector<agi::fs::path> folders;
	if (!FolderOverride().isEmpty()) {
		folders.emplace_back(FolderOverride().toStdString());
		return folders;
	}
	const QString beside = QCoreApplication::applicationDirPath();
	folders.emplace_back((QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
	                      "/dictionaries").toStdString());
	folders.emplace_back((beside + "/dictionaries").toStdString());
	folders.emplace_back((beside + "/../dictionaries").toStdString());
	return folders;
}

agi::fs::path UserDictionaryFolder() {
	if (!FolderOverride().isEmpty()) return agi::fs::path(FolderOverride().toStdString());
	return agi::fs::path((QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
	                      "/dictionaries").toStdString());
}

void SetFolder(QString const& folder) {
	FolderOverride() = folder;
	Current().reset();
	Opened() = false;
}

QStringList Languages() {
	QStringList languages;
	for (auto const& code : subbl::SpellChecker::Languages(DictionaryFolders()))
		languages << QString::fromStdString(code);
	return languages;
}

QString Language() {
	QSettings settings;
	if (settings.contains("spellcheck/language")) return settings.value("spellcheck/language").toString();
	return PickDefault(Languages());
}

void SetLanguage(QString const& language) {
	QSettings().setValue("spellcheck/language", language);
	Reload();
}

void Reload() {
	Current().reset();
	Opened() = false;
}

subbl::SpellChecker *Checker() {
	if (!Opened()) {
		Opened() = true;
		const QString language = Language();
		if (!language.isEmpty())
			Current() = subbl::SpellChecker::Open(language.toStdString(), DictionaryFolders(),
			                                      UserDictionaryFolder());
	}
	return Current().get();
}

}
