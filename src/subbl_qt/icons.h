// Copyright (c) 2026, the Subbl authors
//
// Permission to use, copy, modify, and distribute this software for any purpose with or without
// fee is hereby granted, provided that the above copyright notice and this permission notice
// appear in all copies.
//
// THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS
// SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE
// AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
// WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT,
// NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE
// OF THIS SOFTWARE.
//
// Aegisub Project http://www.aegisub.org/

/// @file icons.h
/// @brief The toolbar icons, out of the pictures packed into the program
/// @ingroup subbl_qt

#pragma once

#include <QIcon>
#include <QString>

namespace subbl_qt {

/// The icon packed under this name, in every size it was packed at.
///
/// The names are Aegisub's own, the ones its commands give in `CMD_ICON`, and the pictures are the
/// ones `respack` packs into the program from `src/bitmaps/button`, so a command shows here what it
/// shows there. An empty icon comes back for a name that was not packed, and a button with one
/// keeps its text, so nothing goes missing from a bar for want of a picture.
QIcon Icon(const char *name);

/// Whether a picture was packed under this name at all.
bool HaveIcon(const char *name);

/// The picture Aegisub's command of this name wears (its CMD_ICON in src/command), which is what
/// Aegisub's menus show beside the entry; null where the command wears none.
const char *CommandIcon(QString const &command);

}   // namespace subbl_qt
