#pragma once
#include "shd_theme.h"

namespace in4 {

enum class ToolsNavAction {
    None = 0,
    BackToHome = 1,
    OpenMaps = 2,
    OpenFarm = 3,
};

// Renders the unified Utility & Events panel.
ToolsNavAction RenderToolsPanel(AppState& state,
                                double nowSec,
                                SendCmdFn sendCmd,
                                bool* requestClose,
                                unsigned int blurTexId);

} // namespace in4
