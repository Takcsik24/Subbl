// The interface language, from the gettext .po files Aegisub uses (po/*.po).
#pragma once
#include <QString>
#include <QStringList>

namespace subbl_qt {

/// The text in the language in use, or the text itself when there is no translation for it.
QString Translate(const char *text);

namespace language {

/// The languages there are translations for, "en_US" first, as in Aegisub's picker.
QStringList Available();
/// The language in use ("en_US" when the text is left as it is).
QString Current();
/// Remember this language and use it from now on. The windows that are already open keep the old text,
/// so Subbl asks to be restarted, as Aegisub does.
void SetCurrent(QString const& code);
/// Read the saved language again (at start-up).
void Load();
/// How many translated lines the current language has.
int Count();
/// The language's own name for itself, for the picker.
QString NameOf(QString const& code);
/// The folders the .po files are looked for in: ?user/locale and ?data/locale.
QStringList Folders();
/// The tests use a folder of their own; an empty name puts it back.
void SetFolderOverride(QString const& folder);

}

}
