#include "colours.h"

#include <algorithm>

#include "paths.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace subbl_qt::colours {

namespace {
// Aegisub's own set, which is always there even with no theme file beside the program.
constexpr const char *kFactory = "Factory";
constexpr const char *kDefaultTheme = "Dracula";   // the window starts dark, so the colours do too

struct Entry {
	const char *name;
	int r, g, b;
	bool bold;
};

// Aegisub's default_config.json, Colour/Subtitle and Colour/Subtitle Grid. The audio colours are not
// here: Subbl has no audio display. The bold flags are Aegisub's Syntax/Bold group.
const Entry kEntries[] = {
	{"Subtitle/Background",                   255, 255, 255, false},
	{"Subtitle/Syntax/Normal",                  0,   0,   0, false},
	{"Subtitle/Syntax/Comment",                 0,   0,   0, true},
	{"Subtitle/Syntax/Drawing Command",         0,   0,   0, true},
	{"Subtitle/Syntax/Drawing X",              90,  40,  40, false},
	{"Subtitle/Syntax/Drawing Y",              40,  90,  40, false},
	{"Subtitle/Syntax/Brackets",               20,  50, 255, false},
	{"Subtitle/Syntax/Slashes",               255,   0, 200, false},
	{"Subtitle/Syntax/Tags",                   90,  90,  90, true},
	{"Subtitle/Syntax/Parameters",             40,  90,  40, false},
	{"Subtitle/Syntax/Error",                 200,   0,   0, false},
	{"Subtitle/Syntax/Background/Error",      255, 200, 200, false},
	{"Subtitle/Syntax/Line Break",            160, 160, 160, true},
	{"Subtitle Grid/Standard",                  0,   0,   0, false},
	{"Subtitle Grid/Background/Background",   255, 255, 255, false},
	{"Subtitle Grid/Selection",                 0,   0,   0, false},
	{"Subtitle Grid/Background/Selection",    206, 255, 231, false},
	{"Subtitle Grid/Background/Comment",      216, 222, 245, false},
	{"Subtitle Grid/Background/Inframe",      255, 253, 234, false},
	{"Subtitle Grid/Background/Selected Comment", 211, 238, 238, false},
	{"Subtitle Grid/Header",                  165, 207, 231, false},
	{"Subtitle Grid/Left Column",             196, 236, 201, false},
	{"Subtitle Grid/Active Border",           255,  91, 239, false},
	{"Subtitle Grid/Lines",                   190, 190, 190, false},
	// Colour/Visual Tools: what the visual typesetting tools draw with (requirements section 7)
	{"Visual Tools/Lines Primary",            187,   0,   0, false},
	{"Visual Tools/Lines Secondary",          106,  32,  19, false},
	{"Visual Tools/Highlight Primary",        255, 169,  40, false},
	{"Visual Tools/Highlight Secondary",      255, 253, 185, false},
};

Entry const *Find(QString const& name) {
	for (auto const& entry : kEntries)
		if (name == QLatin1String(entry.name)) return &entry;
	return nullptr;
}

/// "Subtitle/Syntax/Tags" -> "colour/subtitle_syntax_tags"
QString Key(QString const& name) {
	QString key = name.toLower();
	key.replace('/', '_');
	key.replace(' ', '_');
	return "colour/" + key;
}
}

namespace {
using ThemeMap = QHash<QString, QHash<QString, QColor>>;

bool &NeedsReading() {
	static bool needed = true;
	return needed;
}

/// The theme files, by theme name. Read once; a theme is a small file and there are a dozen of them.
ThemeMap const& Loaded() {
	static ThemeMap themes;
	if (NeedsReading()) {
		NeedsReading() = false;
		themes = [] {
		ThemeMap found;
		for (QString const& folder : {paths::DecodeString(QStringLiteral("?data/themes")),
		                              paths::DecodeString(QStringLiteral("?user/themes"))}) {
			if (folder.isEmpty()) continue;
			for (QFileInfo const& file : QDir(folder).entryInfoList({"*.json"}, QDir::Files, QDir::Name)) {
				QFile handle(file.absoluteFilePath());
				if (!handle.open(QIODevice::ReadOnly)) continue;
				const QJsonObject root = QJsonDocument::fromJson(handle.readAll()).object();
				const QString name = root.value("name").toString(file.completeBaseName());
				if (name.isEmpty() || name == kFactory) continue;
				QHash<QString, QColor> colours;
				const QJsonObject values = root.value("colours").toObject();
				for (auto it = values.begin(); it != values.end(); ++it) {
					const QColor colour(it.value().toString());
					if (colour.isValid() && Find(it.key())) colours.insert(it.key(), colour);
				}
				if (!colours.isEmpty()) found.insert(name, colours);
			}
		}
		return found;
		}();
	}
	return themes;
}
}

void ReloadThemes() { NeedsReading() = true; }

QStringList Themes() {
	QStringList names{kFactory};
	names += Loaded().keys();
	std::sort(names.begin() + 1, names.end());
	return names;
}

QString CurrentTheme() {
	const QString set = QSettings().value("colour/theme", kDefaultTheme).toString();
	return Themes().contains(set) ? set : QString(kFactory);
}

void SetTheme(QString const& theme) {
	QSettings settings;
	// the colours of the theme before, set by hand, would otherwise stay on top of the new one
	for (auto const& entry : kEntries) settings.remove(Key(QLatin1String(entry.name)));
	settings.setValue("colour/theme", theme);
}

void ResetToTheme() {
	QSettings settings;
	for (auto const& entry : kEntries) settings.remove(Key(QLatin1String(entry.name)));
}

QColor Default(QString const& name) {
	if (Entry const *entry = Find(name)) return QColor(entry->r, entry->g, entry->b);
	return {};
}

QColor ThemeColour(QString const& name, QString const& in_theme) {
	Entry const *entry = Find(name);
	if (!entry) return {};
	auto const theme = Loaded().find(in_theme.isEmpty() ? CurrentTheme() : in_theme);
	if (theme != Loaded().end()) {
		auto const colour = theme->find(name);
		// a colour the theme does not name keeps Aegisub's own
		if (colour != theme->end()) return *colour;
	}
	return QColor(entry->r, entry->g, entry->b);
}

QColor Get(QString const& name) {
	if (!Find(name)) return {};
	const QColor colour(QSettings().value(Key(name)).toString());
	return colour.isValid() ? colour : ThemeColour(name);
}

void Set(QString const& name, QColor const& colour) {
	if (!Find(name)) return;
	if (colour.isValid()) QSettings().setValue(Key(name), colour.name(QColor::HexRgb));
	else QSettings().remove(Key(name));
}

bool Bold(QString const& name) {
	Entry const *entry = Find(name);
	return entry && entry->bold;
}

double ShadedAreaAlpha() {
	const double alpha = QSettings().value("colour/visual_tools_shaded_area_alpha",
	                                       kDefaultShadedAreaAlpha).toDouble();
	return std::clamp(alpha, 0.0, 1.0);
}

void SetShadedAreaAlpha(double alpha) {
	QSettings().setValue("colour/visual_tools_shaded_area_alpha", std::clamp(alpha, 0.0, 1.0));
}

QStringList Names() {
	QStringList names;
	for (auto const& entry : kEntries) names << QLatin1String(entry.name);
	return names;
}

}
