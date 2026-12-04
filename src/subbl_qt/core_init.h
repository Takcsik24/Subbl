// One-time setup of the global state the Subbl core expects (log sink, dispatch queue).
#pragma once

namespace subbl_qt {
void InitCore();   ///< safe to call more than once
}
