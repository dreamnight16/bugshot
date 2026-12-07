#pragma once

#include "core/uia_snapshot.h"

namespace bugshot::platform {

// Captures the foreground window's ControlView tree. Must run on a thread that
// can initialise COM as apartment-threaded; the window is sampled at call time,
// so callers should give the user a moment to focus the target window.
UiaSnapshot probeForegroundWindow(int maxDepth = 4, int maxNodes = 200);

} // namespace bugshot::platform
