#pragma once
#include "shd_theme.h"

namespace in4 {

// Renders the !ult 28-weapon × 3-ultimate visual selector in shared SHD frosted glass style.
// Returns true if user clicked "<- 返回目录".
bool RenderUltPanel(const UltCatalog& catalog,
                    AppState& state,
                    double nowSec,
                    SendCmdFn sendCmd,
                    bool* requestClose,
                    unsigned int blurTexId);

} // namespace in4
