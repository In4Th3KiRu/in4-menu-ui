#pragma once
#include "in4_state.h"

namespace in4 {

// Callback issued ONLY when user clicks a button; client never mutates money/inventory locally.
using SendCmdFn = void (*)(const char* consoleCmd);

// Shared SHD glass visual settings across ALL In4 panels (!buy / !ult / !aw / !wm / !xp).
// Aligned with ProjectSvenDivision v0.9.20 frosted glass + SHD orange tactical aesthetic.
struct ShdThemePrefs {
    bool  blurEnabled = true;
    float glassAlpha  = 0.60f; // matches SvenDivision default "毛玻璃不透明度: 0.60"
};

ShdThemePrefs& GetShdThemePrefs();

// Computes the target !buy window rect in viewport coordinates (used for frosted-glass capture).
void GetBuyPanelRect(float dispW, float dispH, float& outX, float& outY, float& outW, float& outH);

// Applies shared SvenDivision-aligned SHD dark frosted glass styling.
// Must be called inside ScopedImGuiContext.
void ApplySdivTacticalTheme();

// Renders the !buy tactical armory window inside ScopedImGuiContext.
// `blurTexId` is the optional blurred backbuffer GL texture ID (0 = pure alpha fallback).
void RenderBuyPanel(const ShopCatalog& catalog,
                    AppState& state,
                    double nowSec,
                    SendCmdFn sendCmd,
                    bool* requestClose,
                    unsigned int blurTexId = 0);

} // namespace in4
