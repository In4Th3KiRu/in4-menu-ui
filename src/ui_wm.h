#pragma once
#include "shd_theme.h"

namespace in4 {

// Sets the active tab inside the !wm panel (0=专精进度, 1=特效设置, 2=个人战绩).
void SetWmPanelTab(int tab);

// Renders the !wm / !fx / !record unified 3-tab terminal in shared SHD frosted glass style.
// Returns true if user clicked "<- 返回目录".
bool RenderWmPanel(const WmCatalog& catalog,
                   AppState& state,
                   double nowSec,
                   SendCmdFn sendCmd,
                   bool* requestClose,
                   unsigned int blurTexId);

} // namespace in4
