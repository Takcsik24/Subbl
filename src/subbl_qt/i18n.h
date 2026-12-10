// Translation hook: the text in the interface language, from the gettext .po files (see translations.h).
#pragma once
#include <QString>

#include "translations.h"

namespace subbl_qt {
inline QString T(const char *text) { return Translate(text); }
}
