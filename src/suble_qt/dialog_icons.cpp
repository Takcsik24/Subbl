// Copyright (c) 2026, the Suble authors
//
// Permission to use, copy, modify, and distribute this software for any
// purpose with or without fee is hereby granted, provided that the above
// copyright notice and this permission notice appear in all copies.
//
// THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
// WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
// MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
// ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
// WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
// ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
// OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

#include "dialog_icons.h"

#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QWindow>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace suble_qt {

void TakeOffTheProgramIcon(QWidget *dialog) {
	// On the dialog's own window: a widget puts the system menu back on any window with a close
	// button, so the hints only stay off there. Qt's Windows frame for a dialog that has a close
	// button but no system menu (QTBUG-2027) is WS_EX_DLGMODALFRAME, which carries no icon.
	QWindow *window = dialog->windowHandle();
	if (!window) return;
	Qt::WindowFlags flags = window->flags();
	if (flags & (Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint)) return;
	if (!(flags & Qt::WindowSystemMenuHint)) return;
	flags &= ~Qt::WindowSystemMenuHint;
	flags |= Qt::CustomizeWindowHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint;
	window->setFlags(flags);
#ifdef Q_OS_WIN
	// That frame hides only the window class's icon. Qt also hands every window the program's icon
	// (a window's icon falls back to the application's, the exe's own), which Windows shows on any
	// frame, so take that back too; Qt has no empty icon to give, as an empty one falls back again.
	const HWND hwnd = reinterpret_cast<HWND>(window->winId());
	SendMessageW(hwnd, WM_SETICON, ICON_SMALL, 0);
	SendMessageW(hwnd, WM_SETICON, ICON_BIG, 0);
	SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
	             SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
#endif
}

namespace {

class DialogIcons : public QObject {
public:
	using QObject::QObject;

	bool eventFilter(QObject *object, QEvent *event) override {
		// Show comes as a dialog is shown, after its window is made but before it is on screen
		if (event->type() == QEvent::Show) {
			auto *dialog = qobject_cast<QDialog *>(object);
			if (dialog && dialog->isWindow() && !dialog->testAttribute(Qt::WA_SetWindowIcon))
				TakeOffTheProgramIcon(dialog);
		}
		return false;
	}
};

}   // namespace

void InstallDialogIcons(QCoreApplication *app, bool on_every_system) {
#ifndef Q_OS_WIN
	if (!on_every_system) return;
#else
	(void)on_every_system;
#endif
	app->installEventFilter(new DialogIcons(app));
}

}   // namespace suble_qt
