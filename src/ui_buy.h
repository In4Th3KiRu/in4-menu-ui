#pragma once
#include "shd_theme.h"

namespace in4 {

// Renders the !buy tactical armory window inside ScopedImGuiContext.
// Returns true if user clicked "<- 返回目录".
bool RenderBuyPanel(const ShopCatalog& catalog,
                    AppState& state,
                    double nowSec,
                    SendCmdFn sendCmd,
                    bool* requestClose,
                    unsigned int blurTexId = 0);

} // namespace in4
