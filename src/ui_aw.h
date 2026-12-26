#pragma once
#include "shd_theme.h"

namespace in4 {

enum class AwNavAction {
    None = 0,
    BackToHome = 1,
    OpenUlt = 2,
};

// Renders the !aw awakening progress & player settings panel in shared SHD frosted glass style.
// Writes selected gun index to *outGunIdx when returning AwNavAction::OpenUlt.
AwNavAction RenderAwPanel(const AwCatalog& catalog,
                          AppState& state,
                          double nowSec,
                          SendCmdFn sendCmd,
                          bool* requestClose,
                          unsigned int blurTexId,
                          int* outGunIdx);

} // namespace in4
