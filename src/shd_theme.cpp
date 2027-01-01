#include "shd_theme.h"
#include "in4_i18n_in4.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace in4 {

namespace {
ShdThemePrefs g_themePrefs;
float         g_uiScale = 1.0f;
float         g_lastAppliedScale = -1.0f;

void ApplyScaledStyleMetrics(float sc) {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding    = 0.0f;
    s.ChildRounding     = 0.0f;
    s.FrameRounding     = 0.0f;
    s.PopupRounding     = 0.0f;
    s.ScrollbarRounding = 0.0f;
    s.GrabRounding      = 0.0f;
    s.TabRounding       = 0.0f;
    s.WindowBorderSize  = std::max(1.0f, std::floor(1.5f * sc + 0.5f));
    s.FrameBorderSize   = 1.0f;
    s.ChildBorderSize   = 1.0f;
    s.WindowPadding     = ImVec2(std::floor(18.0f * sc + 0.5f), std::floor(14.0f * sc + 0.5f));
    s.FramePadding      = ImVec2(std::floor(10.0f * sc + 0.5f), std::floor(6.0f * sc + 0.5f));
    s.ItemSpacing       = ImVec2(std::floor(8.0f * sc + 0.5f),  std::floor(8.0f * sc + 0.5f));
    s.ScrollbarSize     = std::max(8.0f, std::floor(9.0f * sc + 0.5f));
    s.GrabMinSize       = std::max(8.0f, std::floor(10.0f * sc + 0.5f));
}
} // namespace

ShdThemePrefs& GetShdThemePrefs() {
    return g_themePrefs;
}

float GetUiScale() {
    return g_uiScale;
}

ImU32 GlassCol(int r, int g, int b, float alphaScale) {
    int a = static_cast<int>(std::clamp(alphaScale, 0.0f, 1.0f) * 255.0f + 0.5f);
    return IM_COL32(r, g, b, a);
}

void GetMainPanelRect(float dispW, float dispH, float& outX, float& outY, float& outW, float& outH) {
    ComputeMainPanelRect(dispW, dispH, outX, outY, outW, outH);
}

void SyncShdUiScale(float panelW, float panelH, float bakedFontPx) {
    const float nextScale = ComputeUiScale(panelW, panelH);
    g_uiScale = nextScale;
    if (std::fabs(nextScale - g_lastAppliedScale) > 0.005f) {
        ApplyScaledStyleMetrics(nextScale);
        g_lastAppliedScale = nextScale;
    }
    ImGuiIO& io = ImGui::GetIO();
    const float safeBake = (bakedFontPx >= 8.0f) ? bakedFontPx : 16.0f;
    io.FontGlobalScale = (16.0f * nextScale) / safeBake;
}

void ApplySdivTacticalTheme() {
    ApplyScaledStyleMetrics(g_uiScale);
    g_lastAppliedScale = g_uiScale;

    ImVec4* c = ImGui::GetStyle().Colors;
    c[ImGuiCol_WindowBg]             = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c[ImGuiCol_Border]               = ImGui::ColorConvertU32ToFloat4(theme::kOrange);
    c[ImGuiCol_Separator]            = ImGui::ColorConvertU32ToFloat4(theme::kHairline);
    c[ImGuiCol_Text]                 = ImGui::ColorConvertU32ToFloat4(theme::kTextMain);
    c[ImGuiCol_TextDisabled]         = ImGui::ColorConvertU32ToFloat4(theme::kTextMuted);
    c[ImGuiCol_FrameBg]              = ImVec4(0.09f, 0.11f, 0.14f, 0.72f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.14f, 0.17f, 0.21f, 0.85f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.18f, 0.22f, 0.28f, 0.92f);
    c[ImGuiCol_Button]               = ImVec4(0.11f, 0.14f, 0.18f, 0.78f);
    c[ImGuiCol_ButtonHovered]        = ImGui::ColorConvertU32ToFloat4(theme::kOrange);
    c[ImGuiCol_ButtonActive]         = ImGui::ColorConvertU32ToFloat4(theme::kOrangeHover);
    c[ImGuiCol_SliderGrab]           = ImGui::ColorConvertU32ToFloat4(theme::kOrange);
    c[ImGuiCol_SliderGrabActive]     = ImGui::ColorConvertU32ToFloat4(theme::kOrangeHover);
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.06f, 0.08f, 0.10f, 0.35f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.45f, 0.49f, 0.56f, 0.65f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImGui::ColorConvertU32ToFloat4(theme::kOrange);
}

void DrawShdDiamond(ImDrawList* dl, ImVec2 center, float r, ImU32 col) {
    ImVec2 pts[4] = {
        ImVec2(center.x,     center.y - r),
        ImVec2(center.x + r, center.y),
        ImVec2(center.x,     center.y + r),
        ImVec2(center.x - r, center.y),
    };
    dl->AddPolyline(pts, 4, col, ImDrawFlags_Closed, std::max(1.2f, ShdS(1.5f)));
}

float CalcPillWidth(const char* text) {
    return ImGui::CalcTextSize(text).x + ShdS(20.0f);
}

float DrawAlignedPill(ImDrawList* dl, float x, float centerY, const char* text, ImU32 bgCol, ImU32 borderCol, ImU32 textCol) {
    const float h = ShdS(24.0f);
    const float padX = ShdS(10.0f);
    ImVec2 ts = ImGui::CalcTextSize(text);
    const float w = ts.x + padX * 2.0f;
    ImVec2 pMin(x, std::floor(centerY - h * 0.5f));
    ImVec2 pMax(x + w, pMin.y + h);
    dl->AddRectFilled(pMin, pMax, bgCol);
    dl->AddRect(pMin, pMax, borderCol, 0.0f, 0, 1.0f);
    dl->AddText(ImVec2(pMin.x + padX, std::floor(centerY - ts.y * 0.5f)), textCol, text);
    return w;
}

bool BeginShdGlassWindow(const char* id, unsigned int blurTexId, float& outWx, float& outWy, float& outWw, float& outWh) {
    const ImGuiIO& io = ImGui::GetIO();
    GetMainPanelRect(io.DisplaySize.x, io.DisplaySize.y, outWx, outWy, outWw, outWh);
    ImGui::SetNextWindowPos(ImVec2(outWx, outWy), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(outWw, outWh), ImGuiCond_Always);

    const float glassAlpha = std::clamp(g_themePrefs.glassAlpha, 0.35f, 0.90f);
    ImDrawList* bgDl = ImGui::GetBackgroundDrawList();
    ImVec2 pMin(outWx, outWy);
    ImVec2 pMax(outWx + outWw, outWy + outWh);
    if (g_themePrefs.blurEnabled && blurTexId != 0) {
        bgDl->AddImage(static_cast<ImTextureID>(blurTexId), pMin, pMax, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    }
    bgDl->AddRectFilled(pMin, pMax, GlassCol(18, 22, 28, glassAlpha));
    bgDl->AddRect(pMin, pMax, theme::kOrange, 0.0f, 0, std::max(1.5f, ShdS(1.5f)));

    ImGuiWindowFlags winFlags = ImGuiWindowFlags_NoTitleBar
                              | ImGuiWindowFlags_NoResize
                              | ImGuiWindowFlags_NoMove
                              | ImGuiWindowFlags_NoCollapse
                              | ImGuiWindowFlags_NoBackground
                              | ImGuiWindowFlags_NoSavedSettings;
    return ImGui::Begin(id, nullptr, winFlags);
}

bool DrawShdPanelHeader(ImDrawList* dl,
                        float innerLeft, float innerRight, float headerY,
                        const char* kicker, const char* title,
                        bool showBackBtn,
                        const char* pillText, ImU32 pillBg, ImU32 pillBorder, ImU32 pillTextCol,
                        const char* rightBadgeText, ImU32 rightBadgeCol,
                        bool* requestClose,
                        const char* closeLabel,
                        const char* extraBtnLabel,
                        bool* extraBtnClicked) {
    bool backClicked = false;
    const float headerH = ShdS(48.0f);
    const float lineH   = ImGui::GetTextLineHeight();

    DrawShdDiamond(dl, ImVec2(innerLeft + ShdS(5.0f), headerY + lineH * 0.5f), ShdS(4.5f), theme::kOrange);
    dl->AddText(ImVec2(innerLeft + ShdS(15.0f), headerY), theme::kOrange, kicker);

    const float rowCenterY = headerY + ShdS(33.0f);
    float leftX = innerLeft;

    if (showBackBtn) {
        const char* backLabel = UiTr("<- 返回目录", "<- Home");
        const float backW = std::max(ShdS(96.0f), ImGui::CalcTextSize(backLabel).x + ShdS(20.0f));
        const float backH = ShdS(28.0f);
        ImVec2 bMin(leftX, std::floor(rowCenterY - backH * 0.5f));
        ImVec2 bMax(bMin.x + backW, bMin.y + backH);
        ImGui::SetCursorScreenPos(bMin);
        bool hov = ImGui::IsMouseHoveringRect(bMin, bMax);
        if (hov) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
        if (ImGui::Button(backLabel, ImVec2(backW, backH))) {
            backClicked = true;
        }
        if (hov) ImGui::PopStyleColor();
        leftX += backW + ShdS(12.0f);
    }

    ImVec2 titleSz = ImGui::CalcTextSize(title);
    dl->AddText(ImVec2(leftX, std::floor(rowCenterY - titleSz.y * 0.5f)), theme::kTextMain, title);
    leftX += titleSz.x + ShdS(12.0f);

    if (pillText && pillText[0]) {
        leftX += DrawAlignedPill(dl, leftX, rowCenterY, pillText, pillBg, pillBorder, pillTextCol) + ShdS(10.0f);
    }

    if (extraBtnLabel && extraBtnLabel[0]) {
        const float exW = std::max(ShdS(112.0f), ImGui::CalcTextSize(extraBtnLabel).x + ShdS(20.0f));
        const float exH = ShdS(26.0f);
        ImVec2 eMin(leftX, std::floor(rowCenterY - exH * 0.5f));
        ImVec2 eMax(eMin.x + exW, eMin.y + exH);
        ImGui::SetCursorScreenPos(eMin);
        const bool eHov = ImGui::IsMouseHoveringRect(eMin, eMax);
        if (eHov) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
        if (ImGui::Button(extraBtnLabel, ImVec2(exW, exH))) {
            if (extraBtnClicked) *extraBtnClicked = true;
        }
        if (eHov) ImGui::PopStyleColor();
    }

    float rightX = innerRight;
    const char* effectiveCloseLabel = (closeLabel && std::strcmp(closeLabel, "关闭 [O]") == 0)
        ? UiTr("关闭 [O]", "Close [O]")
        : closeLabel;
    const float closeW = std::max(ShdS(80.0f), ImGui::CalcTextSize(effectiveCloseLabel).x + ShdS(20.0f));
    const float closeH = ShdS(28.0f);
    ImVec2 closeMin(rightX - closeW, std::floor(rowCenterY - closeH * 0.5f));
    ImVec2 closeMax(closeMin.x + closeW, closeMin.y + closeH);
    ImGui::SetCursorScreenPos(closeMin);
    bool cHov = ImGui::IsMouseHoveringRect(closeMin, closeMax);
    if (cHov) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(effectiveCloseLabel, ImVec2(closeW, closeH))) {
        if (requestClose) *requestClose = true;
    }
    if (cHov) ImGui::PopStyleColor();
    rightX = closeMin.x - ShdS(14.0f);

    if (rightBadgeText && rightBadgeText[0]) {
        ImVec2 rSz = ImGui::CalcTextSize(rightBadgeText);
        rightX -= rSz.x;
        dl->AddText(ImVec2(rightX, std::floor(rowCenterY - rSz.y * 0.5f)), rightBadgeCol, rightBadgeText);
    }

    float divY = headerY + headerH + ShdS(6.0f);
    dl->AddLine(ImVec2(innerLeft, divY), ImVec2(innerRight, divY), theme::kOrange, std::max(1.0f, ShdS(1.0f)));
    ImGui::SetCursorScreenPos(ImVec2(innerLeft, divY + ShdS(10.0f)));
    return backClicked;
}

void DrawShdPanelFooter(ImDrawList* dl,
                        float innerLeft, float innerRight, float /*unusedFootY*/,
                        const AppState& state, double nowSec,
                        const char* defaultHint) {
    const float ctrlH       = ShdS(26.0f);
    const float sliderW     = ShdS(120.0f);
    const float lblGap      = ShdS(10.0f);
    const float groupGap    = ShdS(14.0f);
    // Always pin footer flush to the bottom-right corner of the panel window across all panels.
    const ImVec2 winPos     = ImGui::GetWindowPos();
    const ImVec2 winSz      = ImGui::GetWindowSize();
    const float footY       = std::floor(winPos.y + winSz.y - ImGui::GetStyle().WindowPadding.y - ctrlH);
    const float footCenterY = footY + ctrlH * 0.5f;

    if (state.toast.active && nowSec < state.toast.expireAt) {
        ImU32 tCol = state.toast.isError ? theme::kRed : (state.toast.isWarn ? theme::kAmber : theme::kGreen);
        const std::string tMsg = TranslateIn4Text(state.toast.text, g_themePrefs.englishUi);
        ImVec2 ts = ImGui::CalcTextSize(tMsg.c_str());
        dl->AddText(ImVec2(innerLeft, std::floor(footCenterY - ts.y * 0.5f)), tCol, tMsg.c_str());
    } else if (defaultHint && defaultHint[0]) {
        ImVec2 hs = ImGui::CalcTextSize(defaultHint);
        dl->AddText(ImVec2(innerLeft, std::floor(footCenterY - hs.y * 0.5f)), theme::kTextMuted, defaultHint);
    }

    const bool wasBlurOn = g_themePrefs.blurEnabled;
    const bool wasEn     = g_themePrefs.englishUi;
    const char* langLbl  = wasEn ? "EN / 中文" : "中文 / EN";
    const char* blurLbl  = wasBlurOn ? UiTr("毛玻璃: 开", "Blur: ON") : UiTr("毛玻璃: 关", "Blur: OFF");
    const char* alphaLbl = UiTr("透明度", "Alpha");
    const float langBtnW  = std::max(ShdS(82.0f), ImGui::CalcTextSize(langLbl).x + ShdS(16.0f));
    const float blurBtnW  = std::max(ShdS(96.0f), ImGui::CalcTextSize(blurLbl).x + ShdS(20.0f));
    const float alphaLblW = ImGui::CalcTextSize(alphaLbl).x;
    const float blurStart = innerRight - sliderW - lblGap - alphaLblW - groupGap - blurBtnW;
    const float langStart = blurStart - ShdS(8.0f) - langBtnW;

    ImGui::SetCursorScreenPos(ImVec2(langStart, footY));
    if (wasEn) {
        ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange);
        ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    }
    if (ImGui::Button(langLbl, ImVec2(langBtnW, ctrlH))) {
        g_themePrefs.englishUi = !wasEn;
        g_themePrefs.dirty = true;
    }
    if (wasEn) ImGui::PopStyleColor(2);

    ImGui::SetCursorScreenPos(ImVec2(blurStart, footY));
    if (wasBlurOn) {
        ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange);
        ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    }
    if (ImGui::Button(blurLbl, ImVec2(blurBtnW, ctrlH))) {
        g_themePrefs.blurEnabled = !wasBlurOn;
        g_themePrefs.dirty = true;
    }
    if (wasBlurOn) ImGui::PopStyleColor(2);

    ImVec2 aSz = ImGui::CalcTextSize(alphaLbl);
    dl->AddText(ImVec2(blurStart + blurBtnW + groupGap, std::floor(footCenterY - aSz.y * 0.5f)),
                theme::kTextMuted, alphaLbl);
    ImGui::SetCursorScreenPos(ImVec2(innerRight - sliderW, footY));
    ImGui::SetNextItemWidth(sliderW);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ShdS(6.0f), ShdS(4.0f)));
    if (ImGui::SliderFloat("##glass_alpha", &g_themePrefs.glassAlpha, 0.35f, 0.90f, "%.2f")) {
        g_themePrefs.dirty = true;
    }
    ImGui::PopStyleVar();
}

} // namespace in4
