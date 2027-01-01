#pragma once
#include "shd_theme.h"

namespace in4 {

// Renders the full 6-tab graphical admin !farm / !event / !cd / player-data / mastery&awaken console (double-verified server-side).
bool RenderFarmPanel(const FarmCatalog& catalog,
                     const WmCatalog& wmCatalog,
                     const AwCatalog& awCatalog,
                     AppState& state,
                     double nowSec,
                     SendCmdFn sendCmd,
                     bool* requestClose,
                     unsigned int blurTexId);

// Resets transient inspect/sync state on map change or reconnect.
void ResetFarmUiSession();

} // namespace in4
