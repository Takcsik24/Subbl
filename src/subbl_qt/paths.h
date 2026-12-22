// Where Subbl keeps its files, the way Aegisub does it (libaegisub Path and src/main.cpp).
//
//   ?data  the folder the program is in; ?data/dictionaries holds the dictionaries that ship with it.
//          An installed Linux copy has it in <prefix>/share/subbl instead, as Aegisub has P_DATA, and
//          takes its dictionaries from /usr/share/hunspell, as Aegisub does there; the macOS app has it
//          in its bundle's SharedSupport, as Aegisub's does.
//   ?user  the person's own folder: %APPDATA%\Subbl on Windows, ~/.local/share/Subbl elsewhere.
//          It holds dictionaries/, autosave/, catalog/ and, when portable, the settings file.
//   ?state the same folder as ?user, as in Aegisub on Windows (libaegisub points both at %APPDATA%)
//
// Portable: a copy that carries its own config file is portable, as in Aegisub, whose main.cpp reads
// ?data/config.json. Subbl's config file is `config.ini`: when one sits next to the program, ?user
// becomes ?data, the settings are written to that same config.ini, and nothing is written outside the
// program's folder. A file named `portable.txt` forces the same without a config file.
#pragma once
#include <QString>
#include <QStringList>

#include <libaegisub/fs.h>

namespace subbl_qt::paths {

/// Set the tokens up. Call it once, after QApplication knows the program's folder.
void Init();
/// The folder ?data stands for, as Aegisub's: the installed one, `installed` (<prefix>/share/subbl on
/// Linux, where Aegisub has its P_DATA), when there is one and it exists; otherwise the program's own
/// folder, which is what Windows, a portable copy and a build run from the source tree all have.
QString DataFolder(QString const& program, QString const& installed);
/// True when the program keeps everything in its own folder.
bool Portable();
/// Decode a path with Aegisub's tokens, such as "?user/dictionaries".
agi::fs::path Decode(QString const& path);
QString DecodeString(QString const& path);
/// The folders dictionaries are looked for in: the person's own first, then the ones that ship.
std::vector<agi::fs::path> DictionaryFolders();
/// Where downloaded dictionaries and the person's own word list go.
agi::fs::path UserDictionaryFolder();
/// Where the automatic copies go ("?user/autosave", the folder Aegisub's manual names).
QString AutosaveFolder();
/// The tests point everything at a folder of their own; an empty name puts it back.
void SetUserFolderOverride(QString const& folder);

}
