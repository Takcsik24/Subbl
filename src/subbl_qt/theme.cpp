#include "theme.h"

#include "i18n.h"

#include <QApplication>
#include <QPalette>
#include <QSettings>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>

namespace subbl_qt::theme {

namespace {
QPalette DarkPalette() {
	// The usual Qt dark set, dark enough for the editor colours that come with it.
	QPalette p;
	const QColor window(0x35, 0x35, 0x35), base(0x2a, 0x2a, 0x2a), text(0xf0, 0xf0, 0xf0),
	             disabled(0x7f, 0x7f, 0x7f), highlight(0x2a, 0x82, 0xda);
	p.setColor(QPalette::Window, window);
	p.setColor(QPalette::WindowText, text);
	p.setColor(QPalette::Base, base);
	p.setColor(QPalette::AlternateBase, window);
	p.setColor(QPalette::ToolTipBase, window);
	p.setColor(QPalette::ToolTipText, text);
	p.setColor(QPalette::Text, text);
	p.setColor(QPalette::Button, window);
	p.setColor(QPalette::ButtonText, text);
	p.setColor(QPalette::BrightText, Qt::red);
	p.setColor(QPalette::Link, highlight);
	p.setColor(QPalette::Highlight, highlight);
	p.setColor(QPalette::HighlightedText, Qt::black);
	p.setColor(QPalette::PlaceholderText, disabled);
	for (QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
		p.setColor(QPalette::Disabled, role, disabled);
	p.setColor(QPalette::Disabled, QPalette::Highlight, QColor(0x50, 0x50, 0x50));
	return p;
}
}

Mode Current() {
	return QSettings().value("interface/theme", "dark").toString() == "light" ? Mode::Light : Mode::Dark;
}

void SetCurrent(Mode mode) {
	QSettings().setValue("interface/theme", mode == Mode::Light ? "light" : "dark");
}

QString NameOf(Mode mode) { return mode == Mode::Light ? T("Light") : T("Dark"); }

void Apply() {
	if (!qApp) return;
	// The style the system gave us, kept so light mode can go back to the native look.
	static const QString native = QApplication::style() ? QApplication::style()->objectName() : QString();
	const bool dark = Current() == Mode::Dark;
	// Dark needs a style that takes a palette of its own, which the native Windows style does not;
	// Fusion does, and looks the same everywhere. Light keeps the system's own style.
	const QString wanted = dark ? QStringLiteral("Fusion") : native;
	if (!wanted.isEmpty() && QApplication::style() &&
	    QApplication::style()->objectName().compare(wanted, Qt::CaseInsensitive) != 0) {
		if (QStyle *style = QStyleFactory::create(wanted)) QApplication::setStyle(style);
	}
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
	// so the standard dialogs and the window frame follow as well
	QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
#endif
	QApplication::setPalette(dark ? DarkPalette() : QApplication::style()->standardPalette());
}

}
