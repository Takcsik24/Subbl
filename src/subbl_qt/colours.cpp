#include "colours.h"

#include <QSettings>

namespace subbl_qt::colours {

namespace {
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
	{"Subtitle/Syntax/Karaoke Template",      128,   0, 192, true},
	{"Subtitle/Syntax/Karaoke Variable",      128,   0, 192, true},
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

QColor Default(QString const& name) {
	if (Entry const *entry = Find(name)) return QColor(entry->r, entry->g, entry->b);
	return {};
}

QColor Get(QString const& name) {
	Entry const *entry = Find(name);
	if (!entry) return {};
	const QString set = QSettings().value(Key(name)).toString();
	const QColor colour(set);
	return colour.isValid() ? colour : QColor(entry->r, entry->g, entry->b);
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

QStringList Names() {
	QStringList names;
	for (auto const& entry : kEntries) names << QLatin1String(entry.name);
	return names;
}

}
