// The colours of the editor, kept and named as Aegisub's "Colour/..." options are, with Aegisub's own
// defaults from default_config.json. The Options window writes them; the grid and the edit box read them.
#pragma once
#include <QColor>
#include <QString>
#include <QStringList>

namespace suble_qt::colours {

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

/// Aegisub option "Colour/Visual Tools/Shaded Area Alpha": how solid the shade over the clipped-out
/// part of a page is, 0 to 1. A number rather than a colour, but it belongs to the same group.
double ShadedAreaAlpha();
void SetShadedAreaAlpha(double alpha);
constexpr double kDefaultShadedAreaAlpha = 0.5;

/// The colour themes: "Factory" (Aegisub's own, built in) and every theme file in ?data/themes and
/// ?user/themes, by name, sorted. The files are sgt0's aegisub-themes sets; see themes/README.md.
QStringList Themes();
/// The theme in use (option "colour/theme"), "Dracula" to begin with.
QString CurrentTheme();
/// Pick a theme. Colours the person set by hand are dropped, so the theme is seen as it is meant to be.
void SetTheme(QString const& theme);
/// What a theme says a colour should be, before anything the person changed. An empty theme name means
/// the one in use; a colour the theme does not name keeps Aegisub's own.
QColor ThemeColour(QString const& name, QString const& theme = QString());
/// Forget the colours the person set by hand, going back to the theme's own.
void ResetToTheme();
/// Read the theme files again (after one was added, or when the tests move the folders).
void ReloadThemes();

}
