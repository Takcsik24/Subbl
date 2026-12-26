#include "theme.h"

#include "i18n.h"

#include <QApplication>
#include <QPalette>
#include <QSettings>
#include <QStyle>
#include <QStyleHints>

namespace suble_qt::theme {

namespace {
QPalette DarkPalette() {
	// The usual Qt dark set, dark enough for the editor colours that come with it.
	const QColor window(0x35, 0x35, 0x35), base(0x2a, 0x2a, 0x2a), text(0xf0, 0xf0, 0xf0),
	             disabled(0x7f, 0x7f, 0x7f), highlight(0x2a, 0x82, 0xda);
	// Built from the button and window colours, so the shades (Light, Midlight, Mid, Dark, Shadow) are
	// worked out from them: a default palette would keep the light theme's, and Fusion etches disabled
	// text with Light, which on this window would be a white copy behind every greyed-out item.
	QPalette p(window, window);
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
	const bool dark = Current() == Mode::Dark;
	// The style stays the one the platform gave us: on Windows 11 and on most desktops it draws dark
	// by itself once the colour scheme says so, and it looks like the rest of the system, which no
	// style of ours would. Only the colour scheme is set here.
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
	QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
#endif
	// Whether a palette of our own is in force. Setting one at all stops Qt from following the system,
	// and the system's greys are the ones the rest of the desktop uses, so ours goes on only where it
	// has to: a style that ignores the colour scheme and would leave a light window behind.
	static bool ours = false;
	const QPalette standard = QApplication::style() ? QApplication::style()->standardPalette() : QPalette();
	if (ours) {
		QApplication::setPalette(standard);
		ours = false;
	}
	if (dark && QApplication::palette().color(QPalette::Window).lightness() >= 128) {
		QApplication::setPalette(DarkPalette());
		ours = true;
	}
}

}
