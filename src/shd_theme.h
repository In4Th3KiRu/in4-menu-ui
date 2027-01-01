#pragma once
#include "in4_state.h"
#include "shd_layout.h"
#include <imgui.h>
#include <cmath>

namespace in4 {

using SendCmdFn = void (*)(const char* consoleCmd);

// Shared SHD glass visual tokens aligned with ProjectSvenDivision v0.9.20
namespace theme {
    constexpr ImU32 kOrange      = IM_COL32(245, 130, 31, 255);  // #F5821F
    constexpr ImU32 kOrangeHover = IM_COL32(255, 154, 61, 255);  // #FF9A3D
    constexpr ImU32 kAmber       = IM_COL32(255, 179, 71, 255);  // #FFB347
    constexpr ImU32 kGreen       = IM_COL32(46, 204, 113, 255);  // #2ECC71
    constexpr ImU32 kRed         = IM_COL32(255, 90, 82, 255);   // #FF5A52
    constexpr ImU32 kTextMain    = IM_COL32(238, 242, 246, 255); // #EEF2F6
    constexpr ImU32 kTextMuted   = IM_COL32(154, 164, 178, 255); // #9AA4B2
    constexpr ImU32 kTextDark    = IM_COL32(18, 22, 28, 255);
    constexpr ImU32 kHairline    = IM_COL32(82, 92, 108, 175);
}

struct ShdThemePrefs {
    bool  blurEnabled = true;
    float glassAlpha  = 0.60f;
    bool  englishUi   = false; // default: Chinese (zh)
    bool  dirty       = false;
};

ShdThemePrefs& GetShdThemePrefs();
inline bool IsEnglishUi() { return GetShdThemePrefs().englishUi; }
inline const char* UiTr(const char* zh, const char* en) { return IsEnglishUi() ? en : zh; }
ImU32 GlassCol(int r, int g, int b, float alphaScale);

void GetMainPanelRect(float dispW, float dispH, float& outX, float& outY, float& outW, float& outH);
float GetUiScale();
inline float ShdS(float px) { return std::floor(px * GetUiScale() + 0.5f); }
void SyncShdUiScale(float panelW, float panelH, float bakedFontPx);
void ApplySdivTacticalTheme();

void DrawShdDiamond(ImDrawList* dl, ImVec2 center, float r, ImU32 col);
float CalcPillWidth(const char* text);
float DrawAlignedPill(ImDrawList* dl, float x, float centerY, const char* text, ImU32 bgCol, ImU32 borderCol, ImU32 textCol);

// Draws the outer frosted-glass backdrop + orange border and opens the borderless window container.
bool BeginShdGlassWindow(const char* id, unsigned int blurTexId, float& outWx, float& outWy, float& outWw, float& outWh);

// Renders unified header with optional "← 返回目录" back button; returns true if back was clicked.
bool DrawShdPanelHeader(ImDrawList* dl,
                        float innerLeft, float innerRight, float headerY,
                        const char* kicker, const char* title,
                        bool showBackBtn,
                        const char* pillText, ImU32 pillBg, ImU32 pillBorder, ImU32 pillTextCol,
                        const char* rightBadgeText, ImU32 rightBadgeCol,
                        bool* requestClose,
                        const char* closeLabel = "关闭 [O]",
                        const char* extraBtnLabel = nullptr,
                        bool* extraBtnClicked = nullptr);

// Renders unified footer with toast + persistent glass controls (毛玻璃开关 + 透明度滑条).
void DrawShdPanelFooter(ImDrawList* dl,
                        float innerLeft, float innerRight, float footY,
                        const AppState& state, double nowSec,
                        const char* defaultHint);

} // namespace in4
