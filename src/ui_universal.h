#pragma once
#include "in4_state.h"
#include "shd_theme.h"
#include <string>

namespace in4 {

void SetUniversalActivePage(const std::string& pageId);
void ResetUniversalUiSession();

// Renders the Universal declarative menu panel (Home grid or active sub-page).
// Returns true if the user clicked "<- 返回主目录" to return to the In4 Deep Home panel
// (only shown when allowBackToIn4Home is true in Hybrid mode).
bool RenderUniversalPanel(const UniversalMenu& fallbackMenu,
                          AppState& state,
                          double nowSec,
                          SendCmdFn sendCmd,
                          bool* requestClose,
                          unsigned int blurTexId,
                          bool allowBackToIn4Home,
                          int* blockedCmdCounter = nullptr,
                          bool* showMenuTakeover = nullptr,
                          bool* showMenuDirty = nullptr);

} // namespace in4
