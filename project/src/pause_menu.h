// castle_crashers - ESC pause menu overlay (ReXGlue 0.15 IUISystem overlay).
#pragma once

#include <memory>

#include <rex/ui/ui_system.h>

namespace castle_crashers {

// Creates the "pause" overlay dialog. Bound to Escape by default
// (setting ui.bind.pause). The SDK settings overlay stays on F4.
std::unique_ptr<rex::ui::IDialog> CreatePauseMenu(rex::ui::IUISystem& ui);

}  // namespace castle_crashers
