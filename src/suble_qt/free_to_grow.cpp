// Copyright (c) 2026, the Suble authors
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

/// @file free_to_grow.cpp
/// @brief Letting a window be made larger than the display it is on
/// @ingroup suble_qt
///
/// This is its own file so that windows.h, with the names it takes for itself, stays out of the
/// rest of the program.

#include "suble_qt/free_to_grow.h"

#include <QtGlobal>

#ifdef Q_OS_WIN

#ifndef NOMINMAX
#	define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#	define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <QAbstractNativeEventFilter>
#include <QByteArray>
#include <QCoreApplication>
#include <QSet>
#include <QWidget>

namespace suble_qt {
namespace {

/// Answers the desktop's question about how large these windows may be made.
class FreeToGrow final : public QAbstractNativeEventFilter {
public:
	void Watch(quintptr window) { windows_.insert(window); }
	void Forget(quintptr window) { windows_.remove(window); }

	bool nativeEventFilter(const QByteArray &type, void *message, qintptr *) override {
		if (type != "windows_generic_MSG" && type != "windows_dispatcher_MSG") return false;
		auto *msg = static_cast<MSG *>(message);
		if (!msg || msg->message != WM_GETMINMAXINFO) return false;
		if (!windows_.contains(reinterpret_cast<quintptr>(msg->hwnd))) return false;
		auto *most = reinterpret_cast<MINMAXINFO *>(msg->lParam);
		if (!most) return false;
		const LONG far_enough = 1 << 16;   // 65536: past any display, and far short of a LONG
		if (most->ptMaxTrackSize.x < far_enough) most->ptMaxTrackSize.x = far_enough;
		if (most->ptMaxTrackSize.y < far_enough) most->ptMaxTrackSize.y = far_enough;
		// The desktop and Qt both still have their say in the rest of it: what a maximised window
		// gets, and how small this one may be made.
		return false;
	}

private:
	QSet<quintptr> windows_;
};

FreeToGrow *Filter() {
	static FreeToGrow filter;
	static bool installed = false;
	if (!installed && QCoreApplication::instance()) {
		QCoreApplication::instance()->installNativeEventFilter(&filter);
		installed = true;
	}
	return &filter;
}

}   // namespace

void KeepItFreeToGrow(QWidget *window) {
	if (window) Filter()->Watch(static_cast<quintptr>(window->winId()));
}

void LetItGoAgain(QWidget *window) {
	if (window) Filter()->Forget(static_cast<quintptr>(window->winId()));
}

}   // namespace suble_qt

#else   // every other desktop leaves a window free to be made larger than the display

namespace suble_qt {
void KeepItFreeToGrow(QWidget *) {}
void LetItGoAgain(QWidget *) {}
}   // namespace suble_qt

#endif
