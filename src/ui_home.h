#pragma once
#include "shd_theme.h"

namespace in4 {

// Renders the unified O-key launcher directory ("主目录") in SHD orange frosted glass.
// Returns the chosen PanelId when user clicks an available card (otherwise stays on Home).
void RenderHomePanel(const ShopCatalog& shopCat,
                     const UltCatalog& ultCat,
                     AppState& state,
                     double nowSec,
                     SendCmdFn sendCmd,
                     bool* requestClose,
                     unsigned int blurTexId);

} // namespace in4
