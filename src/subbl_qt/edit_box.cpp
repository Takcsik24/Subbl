#include "edit_box.h"

#include <QKeyEvent>
#include <QMimeData>

namespace subbl_qt {

void EditBox::keyPressEvent(QKeyEvent *event) {
	const int key = event->key();
	// Aegisub: Ctrl+Shift+Space (Alt+Space on macOS) inserts a hard space, \h.
#ifdef Q_OS_MACOS
	const Qt::KeyboardModifiers hard_space = Qt::AltModifier;
#else
	const Qt::KeyboardModifiers hard_space = Qt::ControlModifier | Qt::ShiftModifier;
#endif
	if (key == Qt::Key_Space && (event->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) == hard_space) {
		insertPlainText(QStringLiteral("\\h"));
		event->accept();
		return;
	}
	if (key == Qt::Key_Return || key == Qt::Key_Enter) {
		const auto mods = event->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier);
		if (mods == Qt::ShiftModifier) insertPlainText(soft_line_break ? QStringLiteral("\\n") : QStringLiteral("\\N"));
		else if (mods == 0 && on_commit) on_commit();
		event->accept();
		return;
	}
	QPlainTextEdit::keyPressEvent(event);
}

void EditBox::insertFromMimeData(const QMimeData *source) {
	if (on_paste_lines && source->hasText() && on_paste_lines(source->text())) return;
	// Pasted line breaks become \N so the text stays one ASS line.
	QString text = source->text();
	text.replace(QStringLiteral("\r\n"), QStringLiteral("\\N"));
	text.replace('\n', QStringLiteral("\\N"));
	text.replace('\r', QStringLiteral("\\N"));
	insertPlainText(text);
}

}
