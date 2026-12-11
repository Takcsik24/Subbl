// The look of the window itself: dark (the default) or light. Aegisub leaves this to the system; Subbl
// carries both, because the editor colours below (colours.h) assume one or the other.
#pragma once
#include <QString>

namespace subbl_qt::theme {

enum class Mode { Dark, Light };

/// The mode in use (option "interface/theme"; dark by default).
Mode Current();
void SetCurrent(Mode mode);
/// Paint the application in the current mode. Call it once at start-up and after the option changes.
void Apply();
/// "Dark" or "Light", for the Options window.
QString NameOf(Mode mode);

}
