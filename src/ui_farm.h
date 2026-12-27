#pragma once
#include "shd_theme.h"

namespace in4 {

// Renders the full 5-tab graphical admin !farm / !event / mastery-reset console (double-verified server-side).
bool RenderFarmPanel(const FarmCatalog& catalog,
                     const WmCatalog& wmCatalog,
                     AppState& state,
                     double nowSec,
                     SendCmdFn sendCmd,
                     bool* requestClose,
                     unsigned int blurTexId);

} // namespace in4
