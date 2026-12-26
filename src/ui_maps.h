#pragma once
#include "shd_theme.h"

namespace in4 {

// Renders the searchable 371-map nomination browser (nom / rnom / unnom / listnom / rtv).
// Returns true if user clicked "<- 返回目录".
bool RenderMapsPanel(const MapCatalog& catalog,
                     AppState& state,
                     double nowSec,
                     SendCmdFn sendCmd,
                     bool* requestClose,
                     unsigned int blurTexId);

} // namespace in4
