// Where Subbl keeps its files, the way Aegisub does it (libaegisub Path and src/main.cpp).
//
//   ?data  the folder the program is in; ?data/dictionaries holds the dictionaries that ship with it
//   ?user  the person's own folder: %APPDATA%\Subbl on Windows, ~/.local/share/Subbl elsewhere.
//          It holds dictionaries/, autosave/, catalog/ and, when portable, the settings file.
//   ?state autosaves and the like; the same folder as ?user, as in Aegisub on Windows
//
// Portable: when a file named `portable.txt` or `config.ini` sits next to the program, ?user becomes
// ?data, so everything stays in the program's own folder and nothing is written outside it.
#pragma once
#include <QString>
#include <QStringList>

#include <libaegisub/fs.h>

namespace subbl_qt::paths {

/// Set the tokens up. Call it once, after QApplication knows the program's folder.
void Init();
/// True when the program keeps everything in its own folder.
bool Portable();
/// Decode a path with Aegisub's tokens, such as "?user/dictionaries".
agi::fs::path Decode(QString const& path);
QString DecodeString(QString const& path);
/// The folders dictionaries are looked for in: the person's own first, then the ones that ship.
std::vector<agi::fs::path> DictionaryFolders();
/// Where downloaded dictionaries and the person's own word list go.
agi::fs::path UserDictionaryFolder();
/// Where the automatic copies go ("?state/autosave", as in Aegisub).
QString AutosaveFolder();
/// The tests point everything at a folder of their own; an empty name puts it back.
void SetUserFolderOverride(QString const& folder);

}
