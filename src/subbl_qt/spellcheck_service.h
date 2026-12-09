// The spell checker the whole window shares: the dialog and the edit box's menu use the same one.
#pragma once
#include <QString>
#include <QStringList>

#include "subbl/spellcheck.h"

namespace subbl_qt::spell {

/// The folders dictionaries are looked for in: the application data folder, beside the application and
/// the folder above it (so a build run from its build folder finds the ones in the source tree).
std::vector<agi::fs::path> DictionaryFolders();
agi::fs::path UserDictionaryFolder();
/// The tests point both of these at a folder of their own; an empty name puts them back.
void SetFolder(QString const& folder);

/// The languages with a dictionary.
QStringList Languages();
/// The language in use; empty when the spell checker is turned off.
QString Language();
void SetLanguage(QString const& language);
/// The checker for the current language, or null when there is none.
subbl::SpellChecker *Checker();
/// Open the current language again (after a word was added or removed).
void Reload();

}
