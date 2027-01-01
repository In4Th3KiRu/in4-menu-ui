#pragma once
#include "in4_showmenu.h"
#include "shd_theme.h"

namespace in4 {

// Computes the screen rectangle for the ShowMenu overlay (used for optional backdrop blur).
void ComputeShowMenuRect(float dispW, float dispH, int lineCount,
                         float& outX, float& outY, float& outW, float& outH);

// Renders a sleek SHD frosted-glass overlay replacing GoldSrc's legacy ShowMenu text popup.
void RenderShowMenuOverlay(ShowMenuState& menu,
                           double nowSec,
                           bool mouseInteractive,
                           SendCmdFn sendCmd,
                           bool* requestCloseShowMenu,
                           bool* requestDisableTakeover,
                           unsigned int blurTexId);

} // namespace in4
