#include "translations.h"

#include "paths.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QLocale>
#include <QSettings>
#include <QTextStream>

namespace subbl_qt {

namespace {

QHash<QByteArray, QString> &Table() {
	static QHash<QByteArray, QString> table;
	return table;
}

QString &CurrentCode() {
	static QString code;
	return code;
}

QString &FolderOverride() {
	static QString folder;
	return folder;
}

/// "a\nb" and the like, as gettext writes them
QString Unescape(QString const& text) {
	QString out;
	out.reserve(text.size());
	for (int i = 0; i < text.size(); ++i) {
		if (text[i] != '\\' || i + 1 >= text.size()) {
			out += text[i];
			continue;
		}
		const QChar next = text[++i];
		switch (next.unicode()) {
		case 'n': out += '\n'; break;
		case 't': out += '\t'; break;
		case 'r': out += '\r'; break;
		case '"': out += '"'; break;
		case '\\': out += '\\'; break;
		default: out += next; break;
		}
	}
	return out;
}

/// The text of a line like: msgid "something"
QString Quoted(QString const& line) {
	const int first = line.indexOf('"');
	const int last = line.lastIndexOf('"');
	if (first < 0 || last <= first) return {};
	return Unescape(line.mid(first + 1, last - first - 1));
}

QHash<QByteArray, QString> ReadPo(QString const& path) {
	QHash<QByteArray, QString> table;
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return table;
	QTextStream in(&file);
	in.setEncoding(QStringConverter::Utf8);

	QString id, text;
	bool in_id = false, in_text = false, fuzzy = false, has_context = false, flags = false;
	auto finish = [&] {
		// gettext leaves out fuzzy and untranslated entries, and an entry with a context is a different
		// string from the one without, so those are left out too
		if (!id.isEmpty() && !text.isEmpty() && !fuzzy && !has_context) table.insert(id.toUtf8(), text);
		id.clear();
		text.clear();
		in_id = in_text = fuzzy = has_context = false;
	};

	while (!in.atEnd()) {
		const QString line = in.readLine().trimmed();
		if (line.startsWith("#,")) {
			// the flags of the entry that follows
			if (flags) fuzzy = false;
			flags = true;
			if (line.contains("fuzzy")) fuzzy = true;
			continue;
		}
		if (line.startsWith('#')) continue;
		if (line.isEmpty()) { finish(); flags = false; continue; }

		if (line.startsWith("msgctxt ")) {
			finish();
			has_context = true;
			continue;
		}
		if (line.startsWith("msgid_plural ")) { in_id = in_text = false; continue; }
		if (line.startsWith("msgid ")) {
			if (!id.isEmpty() && (!text.isEmpty() || !in_id)) finish();
			id = Quoted(line);
			in_id = true;
			in_text = false;
			flags = false;
			continue;
		}
		if (line.startsWith("msgstr[0] ") || line.startsWith("msgstr ")) {
			text = Quoted(line);
			in_text = true;
			in_id = false;
			continue;
		}
		if (line.startsWith("msgstr[")) { in_id = in_text = false; continue; }
		if (line.startsWith('"')) {
			if (in_id) id += Quoted(line);
			else if (in_text) text += Quoted(line);
		}
	}
	finish();
	table.remove(QByteArray());   // the header
	return table;
}

}

QString Translate(const char *text) {
	if (!Table().isEmpty()) {
		auto found = Table().constFind(QByteArray::fromRawData(text, int(qstrlen(text))));
		if (found != Table().constEnd()) return found.value();
	}
	return QString::fromUtf8(text);
}

namespace language {

QStringList Folders() {
	if (!FolderOverride().isEmpty()) return {FolderOverride()};
	return {paths::DecodeString("?user/locale"), paths::DecodeString("?data/locale")};
}

void SetFolderOverride(QString const& folder) {
	FolderOverride() = folder;
	Load();
}

QStringList Available() {
	QStringList codes{"en_US"};
	for (QString const& folder : Folders())
		for (QString const& name : QDir(folder).entryList({"*.po"}, QDir::Files, QDir::Name)) {
			const QString code = name.left(name.size() - 3);
			if (!codes.contains(code)) codes << code;
		}
	return codes;
}

QString NameOf(QString const& code) {
	if (code == "en_US") return QString("English (United States)");
	const QLocale locale(code);
	const QString name = locale.nativeLanguageName();
	if (name.isEmpty()) return code;
	const QString country = locale.nativeTerritoryName();
	return country.isEmpty() ? QString("%1 (%2)").arg(name, code) : QString("%1 (%2)").arg(name, country);
}

QString Current() { return CurrentCode().isEmpty() ? QString("en_US") : CurrentCode(); }

int Count() { return Table().size(); }

void Load() {
	Table().clear();
	CurrentCode() = QSettings().value("app/language", "en_US").toString();
	if (CurrentCode().isEmpty() || CurrentCode() == "en_US") return;
	for (QString const& folder : Folders()) {
		const QString path = folder + "/" + CurrentCode() + ".po";
		if (!QFile::exists(path)) continue;
		Table() = ReadPo(path);
		return;
	}
}

void SetCurrent(QString const& code) {
	QSettings().setValue("app/language", code);
	Load();
}

}

}
