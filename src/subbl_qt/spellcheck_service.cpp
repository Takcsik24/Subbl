#include "spellcheck_service.h"

#include "paths.h"

#include <QSettings>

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
	if (!FolderOverride().isEmpty()) return {agi::fs::path(FolderOverride().toStdString())};
	return paths::DictionaryFolders();
}

agi::fs::path UserDictionaryFolder() {
	if (!FolderOverride().isEmpty()) return agi::fs::path(FolderOverride().toStdString());
	return paths::UserDictionaryFolder();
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
