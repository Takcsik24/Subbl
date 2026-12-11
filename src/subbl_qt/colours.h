// The colours of the editor, kept and named as Aegisub's "Colour/..." options are, with Aegisub's own
// defaults from default_config.json. The Options window writes them; the grid and the edit box read them.
#pragma once
#include <QColor>
#include <QString>
#include <QStringList>

namespace subbl_qt::colours {

/// The colour of an option, by Aegisub's name without the "Colour/" in front ("Subtitle/Syntax/Tags").
/// An option nobody has set gives Aegisub's default; an unknown name gives an invalid colour.
QColor Get(QString const& name);
/// Aegisub's own default for that option, whatever the person has set.
QColor Default(QString const& name);
/// An invalid colour puts the option back to Aegisub's default.
void Set(QString const& name, QColor const& colour);
/// True for the syntax styles Aegisub writes in bold ("Syntax/Tags" and the like, its Syntax/Bold group).
bool Bold(QString const& name);
/// The names this knows, in the order the Options window shows them.
QStringList Names();

}
