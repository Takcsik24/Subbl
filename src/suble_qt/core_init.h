// One-time setup of the global state the Suble core expects (log sink, dispatch queue).
#pragma once

namespace suble_qt {
void InitCore();   ///< safe to call more than once
}
