#include "ui_aw.h"
#include "in4_i18n_in4.h"
#include "in4_net.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>

namespace in4 {

namespace {

int  g_awSelectedGun = 0;
int  g_awFilterMode  = 0; // 0=all, 1=rank>=1, 2=rank==5
bool g_awAutoFocused = false;
char g_awSearch[64]  = "";

bool ContainsCI(const std::string& hay, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    std::string h = hay;
    std::string q = needle;
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return h.find(q) != std::string::npos;
}

const char* RankText(int rank) noexcept {
    switch (rank) {
        case 5:  return UiTr("5觉", "AW5");
        case 4:  return UiTr("4觉", "AW4");
        case 3:  return UiTr("3觉", "AW3");
        case 2:  return UiTr("2觉", "AW2");
        case 1:  return UiTr("1觉", "AW1");
        default: return UiTr("未觉", "None");
    }
}

void SendAwAction(AppState& state, double nowSec, SendCmdFn sendCmd, int action, int arg) {
    if (!sendCmd || !state.connected || state.awVerMismatch) return;
    if (state.pendingAwLock && nowSec < state.pendingAwLockUntil) return;
    std::string cmd = EncodeAwCmd(action, arg);
    if (cmd.empty()) return;
    state.pendingAwLock = true;
    state.pendingAwLockUntil = nowSec + 0.6;
    sendCmd(cmd.c_str());
}

void ComputeProgress(const AwCatalog& catalog, int rank, int ax, float& outFrac, std::string& outLabel) {
    if (rank >= 5) {
        int extra = (ax > catalog.gates[5]) ? ((ax - catalog.gates[5]) / 1000) : 0;
        outFrac = 1.0f;
        char buf[64];
        std::snprintf(buf, sizeof(buf), UiTr("已五觉 · %d 分 (冠名 +%d)", "AW5 Max · %d pts (Title +%d)"), ax, extra);
        outLabel = buf;
        return;
    }
    int nextRank = std::clamp(rank + 1, 1, 5);
    int curBase  = catalog.gates[std::clamp(rank, 0, 4)];
    int nextGate = catalog.gates[nextRank];
    int span = std::max(1, nextGate - curBase);
    int cur  = std::max(0, ax);
    outFrac = std::clamp(static_cast<float>(cur - curBase) / static_cast<float>(span), 0.0f, 1.0f);
    if (cur >= nextGate) outFrac = 1.0f;
    char buf[64];
    std::snprintf(buf, sizeof(buf), UiTr("%d / %d (距 %d觉)", "%d / %d (to AW%d)"), cur, nextGate, nextRank);
    outLabel = buf;
}

} // namespace

AwNavAction RenderAwPanel(const AwCatalog& catalog,
                          AppState& state,
                          double nowSec,
                          SendCmdFn sendCmd,
                          bool* requestClose,
                          unsigned int blurTexId,
                          int* outGunIdx) {
    if (state.pendingAwLock && nowSec >= state.pendingAwLockUntil) {
        state.pendingAwLock = false;
    }

    if (!g_awAutoFocused && state.aw.valid && state.aw.curGun >= 0 && state.aw.curGun < static_cast<int>(catalog.guns.size())) {
        g_awSelectedGun = state.aw.curGun;
        g_awAutoFocused = true;
    }

    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    if (!BeginShdGlassWindow("##in4_aw_terminal", blurTexId, wx, wy, ww, wh)) {
        ImGui::End();
        return AwNavAction::None;
    }

    AwNavAction nav = AwNavAction::None;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    const bool en = IsEnglishUi();
    std::string pillBuf = UiTr("等待握手", "Awaiting Handshake");
    if (state.connected) {
        if (state.awVerMismatch) {
            pillBuf = UiTr("图鉴版本不匹配", "Catalog Mismatch");
        } else if (state.aw.valid) {
            char tmp[64];
            std::snprintf(tmp, sizeof(tmp), UiTr("五觉收藏 %d / 28", "AW5 Collection %d / 28"), state.aw.collection);
            pillBuf = tmp;
        } else {
            pillBuf = UiTr("已连接 · 等待同步", "Connected · Syncing");
        }
    }
    ImU32 pillBg  = !state.connected ? GlassCol(245, 130, 31, 0.20f)
        : (state.awVerMismatch ? GlassCol(255, 90, 82, 0.22f)
        : (state.aw.valid ? GlassCol(46, 204, 113, 0.90f) : GlassCol(245, 130, 31, 0.20f)));
    ImU32 pillBdr = !state.connected ? theme::kOrange
        : (state.awVerMismatch ? theme::kRed : (state.aw.valid ? theme::kGreen : theme::kOrange));
    ImU32 pillCol = (!state.connected || !state.aw.valid) ? theme::kAmber
        : (state.awVerMismatch ? theme::kRed : theme::kTextDark);

    std::string heldBadge = UiTr("手持: 未识别", "Held: Unknown");
    if (state.aw.valid && state.aw.curGun >= 0) {
        if (const AwGun* hg = catalog.FindByIdx(state.aw.curGun)) {
            heldBadge = std::string(UiTr("手持: ", "Held: ")) + TranslateIn4Text(hg->name, en);
        }
    }

    if (DrawShdPanelHeader(dl, innerLeft, innerRight, ImGui::GetCursorScreenPos().y,
                           "SHD // AWAKENING TERMINAL", UiTr("觉醒进度与设置", "Awakening & Settings"),
                           true,
                           pillBuf.c_str(), pillBg, pillBdr, pillCol,
                           heldBadge.c_str(), theme::kAmber,
                           requestClose)) {
        nav = AwNavAction::BackToHome;
    }

    // ==================== Sub-toolbar: HUD toggle, FX toggle, R trigger mode, search ====================
    const float barY = ImGui::GetCursorScreenPos().y;
    const float barH = ShdS(28.0f);
    const bool canCtrl = state.connected && !state.awVerMismatch && state.aw.valid && !state.pendingAwLock;
    const bool hudOn = state.aw.valid && state.aw.IsHudOn();
    const bool fxOn  = state.aw.valid && state.aw.IsFxOn();
    const int  modeR = state.aw.valid ? state.aw.ModeR() : 2;

    ImGui::SetCursorScreenPos(ImVec2(innerLeft, barY));
    if (!canCtrl) ImGui::BeginDisabled();

    const char* hudLbl = hudOn ? UiTr("觉醒面板: 开", "AW HUD: ON") : UiTr("觉醒面板: 关", "AW HUD: OFF");
    const float hudW = std::max(ShdS(120.0f), ImGui::CalcTextSize(UiTr("觉醒面板: 关", "AW HUD: OFF")).x + ShdS(20.0f));
    const bool pushHud = hudOn;
    if (pushHud) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(hudLbl, ImVec2(hudW, barH))) SendAwAction(state, nowSec, sendCmd, 1, 0);
    if (pushHud) ImGui::PopStyleColor(2);

    ImGui::SameLine(0.0f, ShdS(8.0f));
    const char* fxLbl = fxOn ? UiTr("弹道特效: 开", "Tracer FX: ON") : UiTr("弹道特效: 关", "Tracer FX: OFF");
    const float fxW = std::max(ShdS(120.0f), ImGui::CalcTextSize(UiTr("弹道特效: 关", "Tracer FX: OFF")).x + ShdS(20.0f));
    const bool pushFx = fxOn;
    if (pushFx) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(fxLbl, ImVec2(fxW, barH))) SendAwAction(state, nowSec, sendCmd, 2, 0);
    if (pushFx) ImGui::PopStyleColor(2);

    ImGui::SameLine(0.0f, ShdS(14.0f));
    const char* modePrefix = UiTr("大招触发:", "Ult Trigger:");
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "%s", modePrefix);

    const char* mLabels[3] = { UiTr("单击R", "1x R"), UiTr("双击R", "2x R"), UiTr("长按R", "Hold R") };
    for (int m = 1; m <= 3; ++m) {
        ImGui::SameLine(0.0f, ShdS(4.0f));
        const bool sel = (modeR == m);
        const float mw = std::max(ShdS(62.0f), ImGui::CalcTextSize(mLabels[m - 1]).x + ShdS(16.0f));
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        if (ImGui::Button(mLabels[m - 1], ImVec2(mw, barH))) SendAwAction(state, nowSec, sendCmd, 3, m);
        if (sel) ImGui::PopStyleColor(2);
    }

    if (!canCtrl) ImGui::EndDisabled();

    ImGui::SameLine(0.0f, ShdS(10.0f));
    const bool canJump = state.aw.valid && state.aw.curGun >= 0;
    if (!canJump) ImGui::BeginDisabled();
    const char* jumpLbl = UiTr("定位手持", "Focus Held");
    const float jumpW = std::max(ShdS(84.0f), ImGui::CalcTextSize(jumpLbl).x + ShdS(18.0f));
    if (ImGui::Button(jumpLbl, ImVec2(jumpW, barH))) g_awSelectedGun = state.aw.curGun;
    if (!canJump) ImGui::EndDisabled();

    const float searchW = ShdS(220.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerRight - searchW, barY));
    ImGui::SetNextItemWidth(searchW);
    ImGui::InputTextWithHint("##aw_search", UiTr("搜索武器 / 称号 / 阶段...", "Search weapon / title / stage..."), g_awSearch, sizeof(g_awSearch));

    ImGui::SetCursorScreenPos(ImVec2(innerLeft, barY + barH + ShdS(10.0f)));
    const float footerH = ShdS(38.0f);
    const float bodyH = std::max(ShdS(200.0f), ImGui::GetContentRegionAvail().y - footerH);
    const float leftW = std::floor(std::clamp(innerW * 0.30f, ShdS(270.0f), ShdS(390.0f)));
    const float gap = ShdS(12.0f);
    const float rightW = innerW - leftW - gap;

    // ==================== Left: Filter Tabs + 28-Weapon Progress List ====================
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##aw_left", ImVec2(leftW, bodyH), true);
    ImGui::PopStyleColor();

    const float leftInnerW = ImGui::GetContentRegionAvail().x;
    const float filtH = ShdS(24.0f);
    const float filtW = std::floor((leftInnerW - ShdS(8.0f)) / 3.0f);
    const char* fLbls[3] = { UiTr("全部", "All"), UiTr("已觉醒", "Awakened"), UiTr("五觉", "AW5") };
    for (int f = 0; f < 3; ++f) {
        if (f > 0) ImGui::SameLine(0.0f, ShdS(4.0f));
        const bool sel = (g_awFilterMode == f);
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        if (ImGui::Button(fLbls[f], ImVec2(filtW, filtH))) g_awFilterMode = f;
        if (sel) ImGui::PopStyleColor(2);
    }

    ImGui::Dummy(ImVec2(leftInnerW, ShdS(2.0f)));
    ImGui::BeginChild("##aw_guns", ImVec2(leftInnerW, std::max(ShdS(120.0f), ImGui::GetContentRegionAvail().y)), false);
    ImDrawList* ldl = ImGui::GetWindowDrawList();
    const float itemW = ImGui::GetContentRegionAvail().x;
    const float itemH = ShdS(50.0f);
    const float barW  = std::max(3.0f, ShdS(3.0f));

    for (const auto& g : catalog.guns) {
        const int rank = state.aw.valid ? state.aw.ranks[g.idx] : 0;
        const int ax   = state.aw.valid ? state.aw.ax[g.idx]    : 0;

        const std::string gName  = TranslateIn4Text(g.name, en);
        const std::string gCrown = TranslateIn4Text(g.crown, en);
        if (g_awFilterMode == 1 && rank < 1) continue;
        if (g_awFilterMode == 2 && rank < 5) continue;
        if (g_awSearch[0] != '\0') {
            bool match = ContainsCI(g.name, g_awSearch)
                      || ContainsCI(gName, g_awSearch)
                      || ContainsCI(g.tag, g_awSearch)
                      || ContainsCI(g.crown, g_awSearch)
                      || ContainsCI(gCrown, g_awSearch);
            for (int s = 0; s < 5 && !match; ++s) {
                match = ContainsCI(g.stages[s], g_awSearch)
                     || ContainsCI(TranslateIn4Text(g.stages[s], en), g_awSearch);
            }
            if (!match) continue;
        }

        const bool isSel  = (g.idx == g_awSelectedGun);
        const bool isHeld = (state.aw.valid && state.aw.curGun == g.idx);

        ImGui::PushID(g.idx);
        ImVec2 ip = ImGui::GetCursorScreenPos();
        ImVec2 iMax(ip.x + itemW, ip.y + itemH);
        bool clicked = ImGui::InvisibleButton("##aw_gun", ImVec2(itemW, itemH));
        bool hovered = ImGui::IsItemHovered();

        ImU32 bg = isSel
            ? GlassCol(245, 130, 31, 0.22f)
            : (hovered ? GlassCol(245, 130, 31, 0.11f) : GlassCol(16, 20, 26, 0.20f));
        ImU32 bar = isHeld ? theme::kGreen : (rank >= 5 ? theme::kAmber : (isSel ? theme::kOrange : (rank >= 1 ? IM_COL32(245, 130, 31, 180) : theme::kHairline)));
        ImU32 bdr = isSel ? theme::kOrange : (hovered ? IM_COL32(245, 130, 31, 150) : theme::kHairline);

        ldl->AddRectFilled(ip, iMax, bg);
        ldl->AddRectFilled(ip, ImVec2(ip.x + barW, iMax.y), bar);
        ldl->AddRect(ip, iMax, bdr, 0.0f, 0, 1.0f);

        ldl->AddText(ImVec2(ip.x + ShdS(11.0f), ip.y + ShdS(6.0f)),
                     (isSel || rank >= 1) ? theme::kTextMain : theme::kTextMuted, gName.c_str());

        char rTxt[32];
        if (rank >= 5) {
            int extra = (ax > catalog.gates[5]) ? ((ax - catalog.gates[5]) / 1000) : 0;
            std::snprintf(rTxt, sizeof(rTxt), "%s +%d", RankText(rank), extra);
        } else {
            std::snprintf(rTxt, sizeof(rTxt), "%s", isHeld ? UiTr("手持", "HELD") : RankText(rank));
        }
        ImVec2 rSz = ImGui::CalcTextSize(rTxt);
        ldl->AddText(ImVec2(iMax.x - rSz.x - ShdS(10.0f), ip.y + ShdS(6.0f)),
                     isHeld ? theme::kGreen : (rank >= 5 ? theme::kAmber : (rank >= 1 ? theme::kOrange : theme::kTextMuted)),
                     rTxt);

        // Mini progress bar
        float frac = 0.0f;
        std::string progLbl;
        ComputeProgress(catalog, rank, ax, frac, progLbl);
        const float px0 = ip.x + ShdS(11.0f);
        const float px1 = iMax.x - ShdS(10.0f);
        const float py0 = ip.y + ShdS(32.0f);
        const float ph  = std::max(4.0f, ShdS(6.0f));
        ldl->AddRectFilled(ImVec2(px0, py0), ImVec2(px1, py0 + ph), GlassCol(10, 14, 18, 0.72f));
        if (frac > 0.001f) {
            ldl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + (px1 - px0) * frac, py0 + ph),
                               rank >= 5 ? theme::kGreen : theme::kOrange);
        }

        if (clicked) g_awSelectedGun = g.idx;
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::EndChild();

    // ==================== Right: Selected Weapon Awakening Details & 5 Milestones ====================
    ImGui::SameLine(0.0f, gap);
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##aw_detail", ImVec2(rightW, bodyH), true);
    ImGui::PopStyleColor();

    const AwGun* gun = catalog.FindByIdx(g_awSelectedGun);
    if (gun) {
        const int rank = state.aw.valid ? state.aw.ranks[gun->idx] : 0;
        const int ax   = state.aw.valid ? state.aw.ax[gun->idx]    : 0;
        const bool isHeld = (state.aw.valid && state.aw.curGun == gun->idx);
        float frac = 0.0f;
        std::string progLbl;
        ComputeProgress(catalog, rank, ax, frac, progLbl);

        ImDrawList* rdl = ImGui::GetWindowDrawList();
        ImVec2 rp = ImGui::GetCursorScreenPos();
        const float rw = ImGui::GetContentRegionAvail().x;
        const float rh = ImGui::GetContentRegionAvail().y;

        // Top weapon + crown header
        const std::string dName  = TranslateIn4Text(gun->name, en);
        const std::string dCrown = TranslateIn4Text(gun->crown, en);
        std::string kicker = gun->tag;
        if (rank >= 5) {
            int extra = (ax > catalog.gates[5]) ? ((ax - catalog.gates[5]) / 1000) : 0;
            char cBuf[96];
            std::snprintf(cBuf, sizeof(cBuf), UiTr("  ·  五觉冠名: %s +%d", "  ·  AW5 Title: %s +%d"), dCrown.c_str(), extra);
            kicker += cBuf;
        } else {
            kicker += std::string(UiTr("  ·  终极冠名: ", "  ·  Apex Title: ")) + dCrown;
        }
        rdl->AddText(ImVec2(rp.x + ShdS(4.0f), rp.y + ShdS(2.0f)), rank >= 5 ? theme::kAmber : theme::kOrange, kicker.c_str());
        rdl->AddText(ImVec2(rp.x + ShdS(4.0f), rp.y + ShdS(24.0f)), theme::kTextMain, dName.c_str());

        std::string badge = isHeld ? UiTr("当前手持 · ", "HELD · ") : "";
        badge += RankText(rank);
        float bw = CalcPillWidth(badge.c_str());
        DrawAlignedPill(rdl, rp.x + rw - bw - ShdS(4.0f), rp.y + ShdS(24.0f), badge.c_str(),
                        rank >= 5 ? GlassCol(46, 204, 113, 0.90f) : (rank >= 1 ? GlassCol(245, 130, 31, 0.24f) : GlassCol(24, 30, 38, 0.65f)),
                        rank >= 5 ? theme::kGreen : (rank >= 1 ? theme::kOrange : theme::kHairline),
                        rank >= 5 ? theme::kTextDark : (rank >= 1 ? theme::kAmber : theme::kTextMuted));

        // Big progress bar
        const float pBarY = rp.y + ShdS(54.0f);
        const float pBarH = std::max(10.0f, ShdS(16.0f));
        rdl->AddRectFilled(ImVec2(rp.x + ShdS(4.0f), pBarY), ImVec2(rp.x + rw - ShdS(4.0f), pBarY + pBarH), GlassCol(10, 14, 18, 0.78f));
        if (frac > 0.001f) {
            float fillEnd = (rp.x + ShdS(4.0f)) + (rw - ShdS(8.0f)) * frac;
            rdl->AddRectFilled(ImVec2(rp.x + ShdS(4.0f), pBarY), ImVec2(fillEnd, pBarY + pBarH),
                               rank >= 5 ? theme::kGreen : theme::kOrange);
        }
        rdl->AddRect(ImVec2(rp.x + ShdS(4.0f), pBarY), ImVec2(rp.x + rw - ShdS(4.0f), pBarY + pBarH), theme::kHairline, 0.0f, 0, 1.0f);
        ImVec2 plSz = ImGui::CalcTextSize(progLbl.c_str());
        rdl->AddText(ImVec2(rp.x + ShdS(10.0f), std::floor(pBarY + (pBarH - plSz.y) * 0.5f)),
                     theme::kTextMain, progLbl.c_str());

        const float headerBlockH = ShdS(80.0f);
        ImGui::Dummy(ImVec2(rw, headerBlockH));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(rw, ShdS(6.0f)));

        // 5 Awakening Stage Cards
        const float bottomBtnH = ShdS(34.0f);
        const float availH = std::max(ShdS(220.0f), rh - headerBlockH - bottomBtnH - ShdS(28.0f));
        const float sGap = ShdS(8.0f);
        const float sH = std::clamp(std::floor((availH - sGap * 4.0f) / 5.0f), ShdS(42.0f), ShdS(74.0f));
        const float accentW = std::max(3.0f, ShdS(4.0f));

        for (int s = 1; s <= 5; ++s) {
            const bool done = (state.aw.valid && rank >= s);
            const bool curr = (state.aw.valid && rank + 1 == s);
            const int gate  = catalog.gates[s];

            ImVec2 sp = ImGui::GetCursorScreenPos();
            ImVec2 sMax(sp.x + rw, sp.y + sH);
            ImU32 sBg  = done ? GlassCol(46, 204, 113, 0.13f) : (curr ? GlassCol(245, 130, 31, 0.12f) : GlassCol(16, 20, 26, 0.24f));
            ImU32 sBdr = done ? theme::kGreen : (curr ? theme::kOrange : theme::kHairline);

            rdl->AddRectFilled(sp, sMax, sBg);
            rdl->AddRectFilled(sp, ImVec2(sp.x + accentW, sMax.y), sBdr);
            rdl->AddRect(sp, sMax, sBdr, 0.0f, 0, (done || curr) ? std::max(1.2f, ShdS(1.2f)) : 1.0f);

            char leftHdr[64];
            std::snprintf(leftHdr, sizeof(leftHdr), UiTr("0%d · %d觉  (%d 分)", "0%d · AW%d  (%d pts)"), s, s, gate);
            float cy = sp.y + sH * 0.5f;
            ImVec2 lhSz = ImGui::CalcTextSize(leftHdr);
            rdl->AddText(ImVec2(sp.x + ShdS(16.0f), std::floor(cy - lhSz.y * 0.5f)),
                         done ? theme::kGreen : (curr ? theme::kAmber : theme::kTextMuted), leftHdr);

            const std::string stName = TranslateIn4Text(gun->stages[s - 1], en);
            ImVec2 stSz = ImGui::CalcTextSize(stName.c_str());
            rdl->AddText(ImVec2(sp.x + ShdS(190.0f), std::floor(cy - stSz.y * 0.5f)),
                         (done || curr) ? theme::kTextMain : theme::kTextMuted, stName.c_str());

            const char* statusTxt = done ? UiTr("已达成", "Unlocked") : (curr ? UiTr("进行中", "Active") : UiTr("未达成", "Locked"));
            float sw = CalcPillWidth(statusTxt);
            DrawAlignedPill(rdl, sMax.x - sw - ShdS(14.0f), cy, statusTxt,
                            done ? GlassCol(46, 204, 113, 0.88f) : (curr ? GlassCol(245, 130, 31, 0.25f) : GlassCol(24, 30, 38, 0.65f)),
                            done ? theme::kGreen : (curr ? theme::kOrange : theme::kHairline),
                            done ? theme::kTextDark : (curr ? theme::kAmber : theme::kTextMuted));

            ImGui::Dummy(ImVec2(rw, sH + (s < 5 ? sGap : 0.0f)));
        }

        // Bottom shortcut button to !ult for the SAME weapon
        ImGui::Dummy(ImVec2(rw, ShdS(6.0f)));
        const char* ultJumpLbl = UiTr("前往该武器大招终端 (!ult) ->", "Open Ult Selector (!ult) ->");
        const float ultJumpW = std::max(ShdS(220.0f), ImGui::CalcTextSize(ultJumpLbl).x + ShdS(24.0f));
        ImGui::SetCursorScreenPos(ImVec2(rp.x + rw - ultJumpW, ImGui::GetCursorScreenPos().y));
        const bool uHov = ImGui::IsMouseHoveringRect(ImGui::GetCursorScreenPos(),
                                                     ImVec2(ImGui::GetCursorScreenPos().x + ultJumpW,
                                                            ImGui::GetCursorScreenPos().y + ShdS(30.0f)));
        if (uHov) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
        if (ImGui::Button(ultJumpLbl, ImVec2(ultJumpW, ShdS(30.0f)))) {
            if (outGunIdx) *outGunIdx = gun->idx;
            nav = AwNavAction::OpenUlt;
        }
        if (uHov) ImGui::PopStyleColor();
    }

    ImGui::EndChild();

    const float footY = ImGui::GetCursorScreenPos().y + ShdS(6.0f);
    DrawShdPanelFooter(dl, innerLeft, innerRight, footY, state, nowSec,
                       UiTr("[O]/[ESC] 关闭  |  !aw fallback 经典回退  |  五觉满后每 +1000 分晋升冠名",
                            "[O]/[ESC] Close  |  !aw fallback classic menu  |  +1 Title every +1000 pts after AW5"));
    ImGui::End();
    return nav;
}

} // namespace in4
