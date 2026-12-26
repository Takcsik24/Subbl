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

#pragma once

class QCoreApplication;
class QWidget;

namespace suble_qt {

/// Aegisub's dialogs show an icon in their title bar only when they set one (SetIcons(GETICONS(...)),
/// as the Fonts Collector's); the others, the colour picker's among them, show none, as Windows'
/// dialogs do. Qt gives every dialog the program's icon instead. This takes it off a dialog that
/// set none: its window keeps the close button but loses the system menu, and the icon with it
/// (Qt's dialog-without-system-menu flags, QTBUG-2027). A dialog with a minimise or maximise
/// button keeps both, as Qt needs the system menu for those.
void TakeOffTheProgramIcon(QWidget *dialog);

/// Does that for every dialog when it is first shown. Only Windows draws an icon in a dialog's
/// title bar, so elsewhere this does nothing unless on_every_system is set (for the tests).
void InstallDialogIcons(QCoreApplication *app, bool on_every_system = false);

}   // namespace suble_qt
