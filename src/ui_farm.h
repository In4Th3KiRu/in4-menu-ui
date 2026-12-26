#pragma once
#include "shd_theme.h"

namespace in4 {

// Renders the full 4-tab graphical admin !farm & !event console (double-verified server-side).
bool RenderFarmPanel(const FarmCatalog& catalog,
                     AppState& state,
                     double nowSec,
                     SendCmdFn sendCmd,
                     bool* requestClose,
                     unsigned int blurTexId);

} // namespace in4
