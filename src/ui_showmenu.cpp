#include "ui_showmenu.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace in4 {

namespace {

ImU32 MapShowMenuColor(ShowMenuColor c) noexcept {
    switch (c) {
        case ShowMenuColor::Red:    return theme::kRed;
        case ShowMenuColor::Yellow: return theme::kAmber;
        case ShowMenuColor::Dim:    return theme::kTextMuted;
        case ShowMenuColor::White:
        case ShowMenuColor::Default:
        default:                    return theme::kTextMain;
    }
}

} // namespace

void ComputeShowMenuRect(float dispW, float dispH, int lineCount,
                         float& outX, float& outY, float& outW, float& outH) {
    const float sc = GetUiScale();
    const float targetW = std::clamp(std::floor(380.0f * sc + 0.5f), 320.0f, std::min(460.0f * sc, dispW * 0.42f));
    const float estH = (118.0f + static_cast<float>(std::max(2, lineCount)) * 34.0f) * sc;
    const float maxH = dispH * 0.64f;
    outW = targetW;
    outH = std::clamp(estH, 160.0f * sc, std::max(180.0f * sc, maxH));
    outX = std::floor(dispW * 0.025f);
    outY = std::floor(dispH * 0.21f);
}

void RenderShowMenuOverlay(ShowMenuState& menu,
                           double nowSec,
                           bool mouseInteractive,
                           SendCmdFn sendCmd,
                           bool* requestCloseShowMenu,
                           bool* requestDisableTakeover,
                           unsigned int blurTexId) {
    const ImGuiIO& io = ImGui::GetIO();
    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    ComputeShowMenuRect(io.DisplaySize.x, io.DisplaySize.y, static_cast<int>(menu.lines.size()), wx, wy, ww, wh);

    ImGui::SetNextWindowPos(ImVec2(wx, wy), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(ww, wh), ImGuiCond_Always);

    const auto& prefs = GetShdThemePrefs();
    const float glassAlpha = std::clamp(prefs.glassAlpha + 0.08f, 0.42f, 0.92f);
    ImDrawList* bgDl = ImGui::GetBackgroundDrawList();
    ImVec2 pMin(wx, wy);
    ImVec2 pMax(wx + ww, wy + wh);
    if (prefs.blurEnabled && blurTexId != 0) {
        bgDl->AddImage(static_cast<ImTextureID>(blurTexId), pMin, pMax, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    }
    bgDl->AddRectFilled(pMin, pMax, GlassCol(18, 22, 28, glassAlpha));
    bgDl->AddRectFilled(pMin, ImVec2(pMin.x + std::max(3.0f, ShdS(3.5f)), pMax.y), theme::kOrange);
    bgDl->AddRect(pMin, pMax, theme::kOrange, 0.0f, 0, std::max(1.2f, ShdS(1.4f)));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar
                           | ImGuiWindowFlags_NoResize
                           | ImGuiWindowFlags_NoMove
                           | ImGuiWindowFlags_NoCollapse
                           | ImGuiWindowFlags_NoBackground
                           | ImGuiWindowFlags_NoSavedSettings;
    if (!mouseInteractive) flags |= ImGuiWindowFlags_NoInputs;

    if (!ImGui::Begin("##in4_showmenu_overlay", nullptr, flags)) {
        ImGui::End();
        return;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;
    const float headerY = ImGui::GetCursorScreenPos().y;

    DrawShdDiamond(dl, ImVec2(innerLeft + ShdS(5.0f), headerY + ImGui::GetTextLineHeight() * 0.5f), ShdS(4.0f), theme::kOrange);
    dl->AddText(ImVec2(innerLeft + ShdS(14.0f), headerY), theme::kOrange, "SHD // LEGACY MENU");

    if (menu.expireAt > 0.0) {
        const int remSec = std::max(0, static_cast<int>(std::ceil(menu.expireAt - nowSec)));
        char tbuf[24];
        std::snprintf(tbuf, sizeof(tbuf), "%ds", remSec);
        ImVec2 tsz = ImGui::CalcTextSize(tbuf);
        dl->AddText(ImVec2(innerRight - tsz.x, headerY), theme::kAmber, tbuf);
    }

    const float titleY = headerY + ShdS(20.0f);
    dl->AddText(ImVec2(innerLeft, titleY), theme::kTextMain, menu.title.c_str());

    if (mouseInteractive) {
        const char* origLbl = UiTr("原版", "Vanilla");
        const float bw = std::max(ShdS(48.0f), ImGui::CalcTextSize(origLbl).x + ShdS(14.0f));
        ImGui::SetCursorScreenPos(ImVec2(innerRight - bw, titleY - ShdS(2.0f)));
        if (ImGui::Button(origLbl, ImVec2(bw, ShdS(22.0f)))) {
            if (requestDisableTakeover) *requestDisableTakeover = true;
        }
    }

    const float divY = titleY + ShdS(26.0f);
    dl->AddLine(ImVec2(innerLeft, divY), ImVec2(innerRight, divY), theme::kOrange, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerLeft, divY + ShdS(8.0f)));

    const float footH = ShdS(24.0f);
    const float bodyH = std::max(ShdS(40.0f), ImGui::GetContentRegionAvail().y - footH);
    ImGui::BeginChild("##sm_rows", ImVec2(innerW, bodyH), false);
    ImDrawList* cdl = ImGui::GetWindowDrawList();
    const float aw = ImGui::GetContentRegionAvail().x;

    for (size_t i = 0; i < menu.lines.size(); ++i) {
        const ShowMenuLine& ln = menu.lines[i];
        ImGui::PushID(static_cast<int>(i));

        if (ln.slot >= 1 && ln.slot <= 10) {
            const float rh = ShdS(28.0f);
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImVec2 pMax(p.x + aw, p.y + rh);
            bool clicked = false;
            bool hovered = false;
            if (mouseInteractive && ln.selectable) {
                clicked = ImGui::InvisibleButton("##sm_opt", ImVec2(aw, rh));
                hovered = ImGui::IsItemHovered();
            } else {
                ImGui::Dummy(ImVec2(aw, rh));
            }

            ImU32 rowBg = hovered
                ? GlassCol(245, 130, 31, 0.24f)
                : (ln.selectable ? GlassCol(20, 26, 34, 0.45f) : GlassCol(16, 20, 26, 0.16f));
            ImU32 rowBdr = hovered ? theme::kOrange : (ln.selectable ? theme::kHairline : GlassCol(82, 92, 108, 70));
            cdl->AddRectFilled(p, pMax, rowBg);
            cdl->AddRect(p, pMax, rowBdr);

            char kbuf[8];
            std::snprintf(kbuf, sizeof(kbuf), "%d", ln.slot == 10 ? 0 : ln.slot);
            const float kw = ShdS(22.0f);
            const float kh = ShdS(20.0f);
            ImVec2 kp(p.x + ShdS(5.0f), p.y + (rh - kh) * 0.5f);
            ImVec2 kMax(kp.x + kw, kp.y + kh);
            cdl->AddRectFilled(kp, kMax, ln.selectable ? (hovered ? theme::kOrange : GlassCol(245, 130, 31, 0.22f)) : GlassCol(40, 46, 56, 0.40f));
            cdl->AddRect(kp, kMax, ln.selectable ? theme::kOrange : theme::kHairline);
            ImVec2 ksz = ImGui::CalcTextSize(kbuf);
            cdl->AddText(ImVec2(kp.x + (kw - ksz.x) * 0.5f, kp.y + (kh - ksz.y) * 0.5f),
                         ln.selectable ? (hovered ? theme::kTextDark : theme::kAmber) : theme::kTextMuted, kbuf);

            ImU32 txtCol = ln.selectable ? MapShowMenuColor(ln.color) : theme::kTextMuted;
            ImVec2 tsz = ImGui::CalcTextSize(ln.text.c_str());
            cdl->AddText(ImVec2(kMax.x + ShdS(8.0f), p.y + (rh - tsz.y) * 0.5f), txtCol, ln.text.c_str());

            if (!ln.rightText.empty()) {
                ImVec2 rsz = ImGui::CalcTextSize(ln.rightText.c_str());
                cdl->AddText(ImVec2(pMax.x - rsz.x - ShdS(8.0f), p.y + (rh - rsz.y) * 0.5f), theme::kAmber, ln.rightText.c_str());
            }

            if (clicked && sendCmd) {
                const std::string cmd = EncodeMenuSelectCmd(ln.slot);
                if (!cmd.empty()) sendCmd(cmd.c_str());
                if (requestCloseShowMenu) *requestCloseShowMenu = true;
            }
        } else {
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImU32 col = MapShowMenuColor(ln.color);
            cdl->AddText(ImVec2(p.x + ShdS(4.0f), p.y + ShdS(2.0f)), col, ln.text.c_str());
            if (!ln.rightText.empty()) {
                ImVec2 rsz = ImGui::CalcTextSize(ln.rightText.c_str());
                cdl->AddText(ImVec2(p.x + aw - rsz.x - ShdS(6.0f), p.y + ShdS(2.0f)), theme::kTextMuted, ln.rightText.c_str());
            }
            ImGui::Dummy(ImVec2(aw, ShdS(22.0f)));
        }
        ImGui::PopID();
    }
    ImGui::EndChild();

    const char* hint = mouseInteractive
        ? UiTr("鼠标点击或 [1-9/0] 选择  |  [ESC] 关闭", "Click or press [1-9/0]  |  [ESC] Close")
        : UiTr("[1-9/0] 按键直选  |  不影响战斗瞄准", "Press [1-9/0]  |  Aim unaffected");
    const float fy = std::floor(wy + wh - ImGui::GetStyle().WindowPadding.y - ShdS(16.0f));
    dl->AddText(ImVec2(innerLeft, fy), theme::kTextMuted, hint);
    ImGui::End();
}

} // namespace in4
