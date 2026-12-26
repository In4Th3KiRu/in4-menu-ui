#pragma once
#include "shd_theme.h"

namespace in4 {

// Renders the !xp level / prestige / HP-AP 300 / 11 prestige skills / aura terminal.
// Returns true if user clicked "<- 返回目录".
bool RenderXpPanel(const XpCatalog& catalog,
                   AppState& state,
                   double nowSec,
                   SendCmdFn sendCmd,
                   bool* requestClose,
                   unsigned int blurTexId);

} // namespace in4
