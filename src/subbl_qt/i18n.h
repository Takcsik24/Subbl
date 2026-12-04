// Translation hook. Gettext comes later; until then this returns the source text.
#pragma once
#include <QString>

namespace subbl_qt {
inline QString T(const char *text) { return QString::fromUtf8(text); }
}
