#include "ui_ult.h"
#include "in4_i18n_in4.h"
#include "in4_net.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>

namespace in4 {

namespace {

int  g_selectedGun = 0;
bool g_autoPickedHeld = false;
char g_ultSearch[64] = "";

bool ContainsCI(const std::string& hay, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    std::string h = hay;
    std::string q = needle;
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return h.find(q) != std::string::npos;
}

const char* LimitBadgeText(int lim) noexcept {
    if (lim >= 2) return UiTr("5觉全解", "AW5 Max");
    if (lim == 1) return UiTr("3觉解锁", "AW3 Open");
    if (lim == 0) return UiTr("1觉解锁", "AW1 Open");
    return UiTr("未满级", "Locked");
}

const char* SlotReqText(int slot) noexcept {
    if (slot == 0) return UiTr("要求: 1觉", "Req: AW1");
    if (slot == 1) return UiTr("要求: 3觉", "Req: AW3");
    return UiTr("要求: 5觉", "Req: AW5");
}

void SendUltAction(AppState& state, double nowSec, SendCmdFn sendCmd, int gunIdx, int slot) {
    if (!sendCmd || !state.connected || state.ultVerMismatch) return;
    if (state.pendingUltLock && nowSec < state.pendingUltLockUntil) return;
    std::string cmd = EncodeUltCmd(gunIdx, slot);
    if (cmd.empty()) return;
    state.pendingUltLock = true;
    state.pendingUltLockUntil = nowSec + 0.8;
    sendCmd(cmd.c_str());
}

} // namespace

void SetUltSelectedGun(int gunIdx) {
    if (gunIdx >= 0 && gunIdx < kUltGunCount) {
        g_selectedGun = gunIdx;
        g_autoPickedHeld = true;
    }
}

bool RenderUltPanel(const UltCatalog& catalog,
                    AppState& state,
                    double nowSec,
                    SendCmdFn sendCmd,
                    bool* requestClose,
                    unsigned int blurTexId) {
    if (state.pendingUltLock && nowSec >= state.pendingUltLockUntil) {
        state.pendingUltLock = false;
    }

    // Automatically focus the player's currently held weapon once when valid snapshot arrives
    if (!g_autoPickedHeld && state.ult.valid && state.ult.curGun >= 0 && state.ult.curGun < static_cast<int>(catalog.guns.size())) {
        g_selectedGun = state.ult.curGun;
        g_autoPickedHeld = true;
    }

    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    if (!BeginShdGlassWindow("##in4_ult_terminal", blurTexId, wx, wy, ww, wh)) {
        ImGui::End();
        return false;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    const bool en = IsEnglishUi();
    const char* pillTxt = !state.connected ? UiTr("等待握手", "Awaiting Handshake")
        : (state.ultVerMismatch ? UiTr("图鉴版本不匹配", "Catalog Mismatch")
        : (state.ult.IsActive() ? UiTr("大招释放中 · 暂不可换", "Ult Active · Locked") : UiTr("已连接 · 双击 R 释放大招", "Connected · Double-Tap R")));
    ImU32 pillBg  = !state.connected ? GlassCol(245, 130, 31, 0.20f)
        : (state.ultVerMismatch ? GlassCol(255, 90, 82, 0.22f)
        : (state.ult.IsActive() ? GlassCol(245, 130, 31, 0.24f) : GlassCol(46, 204, 113, 0.90f)));
    ImU32 pillBdr = !state.connected ? theme::kOrange
        : (state.ultVerMismatch ? theme::kRed
        : (state.ult.IsActive() ? theme::kOrange : theme::kGreen));
    ImU32 pillCol = (!state.connected || state.ult.IsActive()) ? theme::kAmber
        : (state.ultVerMismatch ? theme::kRed : theme::kTextDark);

    std::string heldBadge = UiTr("手持: 未识别", "Held: Unknown");
    if (state.ult.valid && state.ult.curGun >= 0) {
        if (const UltGun* hg = catalog.FindByIdx(state.ult.curGun)) {
            heldBadge = std::string(UiTr("手持: ", "Held: ")) + TranslateIn4Text(hg->name, en);
        }
    }

    bool backClicked = DrawShdPanelHeader(dl, innerLeft, innerRight, ImGui::GetCursorScreenPos().y,
                                          "SHD // ULTIMATE SELECTOR", UiTr("武器大招终端", "Ultimate Selector"),
                                          true,
                                          pillTxt, pillBg, pillBdr, pillCol,
                                          heldBadge.c_str(), theme::kAmber,
                                          requestClose);

    // Sub-toolbar: auto-equip toggle + jump-to-held + search
    const float barY = ImGui::GetCursorScreenPos().y;
    const float barBtnH = ShdS(28.0f);
    const bool canCtrl = state.connected && !state.ultVerMismatch && state.ult.valid && !state.ult.IsActive() && !state.pendingUltLock;
    const bool isAuto = state.ult.valid && state.ult.IsAuto();
    const char* autoLbl = isAuto ? UiTr("自动装备最高档: 开", "Auto-Equip Highest: ON") : UiTr("自动装备最高档: 关", "Auto-Equip Highest: OFF");
    const float autoW = std::max(ShdS(210.0f), ImGui::CalcTextSize(UiTr("自动装备最高档: 关", "Auto-Equip Highest: OFF")).x + ShdS(24.0f));
    const char* jumpLbl = UiTr("定位当前手持武器", "Focus Held Weapon");
    const float jumpW = std::max(ShdS(148.0f), ImGui::CalcTextSize(jumpLbl).x + ShdS(24.0f));

    ImGui::SetCursorScreenPos(ImVec2(innerLeft, barY));
    if (!canCtrl) ImGui::BeginDisabled();
    const bool pushedAuto = isAuto;
    if (pushedAuto) {
        ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange);
        ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    }
    if (ImGui::Button(autoLbl, ImVec2(autoW, barBtnH))) {
        SendUltAction(state, nowSec, sendCmd, 0, kUltSlotAuto);
    }
    if (pushedAuto) ImGui::PopStyleColor(2);
    if (!canCtrl) ImGui::EndDisabled();

    ImGui::SameLine(0.0f, ShdS(8.0f));
    const bool canJump = state.ult.valid && state.ult.curGun >= 0;
    if (!canJump) ImGui::BeginDisabled();
    if (ImGui::Button(jumpLbl, ImVec2(jumpW, barBtnH))) {
        g_selectedGun = state.ult.curGun;
    }
    if (!canJump) ImGui::EndDisabled();

    const float searchW = ShdS(240.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerRight - searchW, barY));
    ImGui::SetNextItemWidth(searchW);
    ImGui::InputTextWithHint("##ult_search", UiTr("搜索武器 / 分组 / 大招...", "Search weapon / group / ult..."), g_ultSearch, sizeof(g_ultSearch));

    ImGui::SetCursorScreenPos(ImVec2(innerLeft, barY + barBtnH + ShdS(10.0f)));
    const float footerH = ShdS(38.0f);
    const float bodyH = std::max(ShdS(200.0f), ImGui::GetContentRegionAvail().y - footerH);
    const float leftW = std::floor(std::clamp(innerW * 0.28f, ShdS(260.0f), ShdS(360.0f)));
    const float gap = ShdS(12.0f);
    const float rightW = innerW - leftW - gap;

    // ==================== Left: 28-Weapon List ====================
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##ult_guns", ImVec2(leftW, bodyH), true);
    ImGui::PopStyleColor();

    ImDrawList* ldl = ImGui::GetWindowDrawList();
    const float itemW = ImGui::GetContentRegionAvail().x;
    const float itemH = ShdS(48.0f);
    const float barW = std::max(3.0f, ShdS(3.0f));

    for (const auto& g : catalog.guns) {
        const std::string gName = TranslateIn4Text(g.name, en);
        const std::string gGrp  = TranslateIn4Text(g.groupName, en);
        if (g_ultSearch[0] != '\0') {
            bool match = ContainsCI(g.name, g_ultSearch)
                      || ContainsCI(gName, g_ultSearch)
                      || ContainsCI(g.tag, g_ultSearch)
                      || ContainsCI(g.groupName, g_ultSearch)
                      || ContainsCI(gGrp, g_ultSearch)
                      || ContainsCI(g.ults[0].name, g_ultSearch)
                      || ContainsCI(TranslateIn4Text(g.ults[0].name, en), g_ultSearch)
                      || ContainsCI(g.ults[1].name, g_ultSearch)
                      || ContainsCI(TranslateIn4Text(g.ults[1].name, en), g_ultSearch)
                      || ContainsCI(g.ults[2].name, g_ultSearch)
                      || ContainsCI(TranslateIn4Text(g.ults[2].name, en), g_ultSearch);
            if (!match) continue;
        }

        const bool isSel  = (g.idx == g_selectedGun);
        const bool isHeld = (state.ult.valid && state.ult.curGun == g.idx);
        const int  lim    = state.ult.valid ? state.ult.limits[g.idx] : -1;

        ImGui::PushID(g.idx);
        ImVec2 ip = ImGui::GetCursorScreenPos();
        ImVec2 iMax(ip.x + itemW, ip.y + itemH);
        bool clicked = ImGui::InvisibleButton("##gun", ImVec2(itemW, itemH));
        bool hovered = ImGui::IsItemHovered();

        ImU32 bg = isSel
            ? GlassCol(245, 130, 31, 0.22f)
            : (hovered ? GlassCol(245, 130, 31, 0.11f) : GlassCol(16, 20, 26, 0.20f));
        ImU32 bar = isHeld ? theme::kGreen : (isSel ? theme::kOrange : (lim >= 0 ? theme::kAmber : theme::kHairline));
        ImU32 bdr = isSel ? theme::kOrange : (hovered ? IM_COL32(245, 130, 31, 150) : theme::kHairline);

        ldl->AddRectFilled(ip, iMax, bg);
        ldl->AddRectFilled(ip, ImVec2(ip.x + barW, iMax.y), bar);
        ldl->AddRect(ip, iMax, bdr, 0.0f, 0, 1.0f);

        ldl->AddText(ImVec2(ip.x + ShdS(11.0f), ip.y + ShdS(7.0f)), (isSel || lim >= 0) ? theme::kTextMain : theme::kTextMuted, gName.c_str());
        std::string sub = gGrp + " · " + (isHeld ? UiTr("[手持] ", "[HELD] ") : "") + LimitBadgeText(lim);
        ldl->AddText(ImVec2(ip.x + ShdS(11.0f), ip.y + ShdS(26.0f)),
                     isHeld ? theme::kGreen : (lim >= 0 ? theme::kAmber : theme::kTextMuted), sub.c_str());

        if (clicked) g_selectedGun = g.idx;
        ImGui::PopID();
    }
    ImGui::EndChild();

    // ==================== Right: 3 Ultimate Cards for Selected Weapon ====================
    ImGui::SameLine(0.0f, gap);
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##ult_detail", ImVec2(rightW, bodyH), true);
    ImGui::PopStyleColor();

    const UltGun* gun = catalog.FindByIdx(g_selectedGun);
    if (gun) {
        const int lim  = state.ult.valid ? state.ult.limits[gun->idx] : -1;
        const int pick = state.ult.valid ? state.ult.picks[gun->idx] : 0;
        const bool isHeld = (state.ult.valid && state.ult.curGun == gun->idx);

        ImDrawList* rdl = ImGui::GetWindowDrawList();
        ImVec2 rp = ImGui::GetCursorScreenPos();
        const float rw = ImGui::GetContentRegionAvail().x;
        const float rh = ImGui::GetContentRegionAvail().y;

        // Weapon detail header
        const std::string dGrp  = TranslateIn4Text(gun->groupName, en);
        const std::string dName = TranslateIn4Text(gun->name, en);
        rdl->AddText(ImVec2(rp.x + ShdS(4.0f), rp.y + ShdS(2.0f)), theme::kOrange,
                     ("[" + dGrp + "]  " + gun->tag).c_str());
        rdl->AddText(ImVec2(rp.x + ShdS(4.0f), rp.y + ShdS(24.0f)), theme::kTextMain, dName.c_str());

        std::string stBadge = isHeld ? UiTr("当前手持 · ", "HELD · ") : "";
        stBadge += LimitBadgeText(lim);
        float bw = CalcPillWidth(stBadge.c_str());
        DrawAlignedPill(rdl, rp.x + rw - bw - ShdS(4.0f), rp.y + ShdS(24.0f), stBadge.c_str(),
                        lim >= 0 ? GlassCol(46, 204, 113, 0.22f) : GlassCol(24, 30, 38, 0.65f),
                        lim >= 0 ? theme::kGreen : theme::kHairline,
                        lim >= 0 ? theme::kGreen : theme::kTextMuted);

        const float headerBlockH = ShdS(48.0f);
        ImGui::Dummy(ImVec2(rw, headerBlockH));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(rw, ShdS(6.0f)));

        const float cardGap = ShdS(10.0f);
        const float availCardsH = std::max(ShdS(320.0f), rh - headerBlockH - ShdS(24.0f));
        const float ch = std::clamp(std::floor((availCardsH - cardGap * 2.0f) / 3.0f), ShdS(108.0f), ShdS(168.0f));
        const float padTop = std::max(ShdS(10.0f), std::floor((ch - ShdS(92.0f)) * 0.5f));
        const float accentW = std::max(3.0f, ShdS(4.0f));
        const char* equipLbl = UiTr("装备此招", "Equip");
        const char* lockedLbl = UiTr("未解锁", "Locked");
        const char* equippedLbl = UiTr("已装备", "Equipped");
        const float btnW = std::max(ShdS(98.0f), ImGui::CalcTextSize(equipLbl).x + ShdS(26.0f));
        const float btnH = ShdS(32.0f);

        // 3 Ultimate choice cards
        for (int s = 0; s < 3; ++s) {
            const UltEntry& u = gun->ults[s];
            const std::string uName  = TranslateIn4Text(u.name, en);
            const std::string uBrief = TranslateIn4Text(u.brief, en);
            const bool unlocked = (state.ult.valid && s <= lim);
            const bool equipped = (state.ult.valid && lim >= 0 && pick == s);

            ImGui::PushID(s);
            ImVec2 cp = ImGui::GetCursorScreenPos();
            ImVec2 cMax(cp.x + rw, cp.y + ch);

            bool hov = ImGui::IsMouseHoveringRect(cp, cMax);
            ImU32 cBg = equipped
                ? GlassCol(46, 204, 113, 0.14f)
                : (hov && unlocked ? GlassCol(245, 130, 31, 0.12f) : GlassCol(16, 20, 26, 0.26f));
            ImU32 cBdr = equipped ? theme::kGreen : (unlocked ? (hov ? theme::kOrange : IM_COL32(245, 130, 31, 150)) : theme::kHairline);
            ImU32 cBar = equipped ? theme::kGreen : (unlocked ? theme::kOrange : theme::kHairline);

            rdl->AddRectFilled(cp, cMax, cBg);
            rdl->AddRectFilled(cp, ImVec2(cp.x + accentW, cMax.y), cBar);
            rdl->AddRect(cp, cMax, cBdr, 0.0f, 0, equipped ? std::max(1.5f, ShdS(1.5f)) : 1.0f);

            char tierBuf[64];
            std::snprintf(tierBuf, sizeof(tierBuf), "SLOT 0%d  |  %s", s + 1, SlotReqText(s));
            rdl->AddText(ImVec2(cp.x + ShdS(16.0f), cp.y + padTop), unlocked ? theme::kAmber : theme::kTextMuted, tierBuf);
            rdl->AddText(ImVec2(cp.x + ShdS(16.0f), cp.y + padTop + ShdS(22.0f)), unlocked ? theme::kTextMain : theme::kTextMuted, uName.c_str());

            char statBuf[64];
            std::snprintf(statBuf, sizeof(statBuf), UiTr("持续 %ds  /  冷却 %ds", "Dur %ds  /  CD %ds"), u.timeSec, u.waitSec);
            rdl->AddText(ImVec2(cp.x + ShdS(16.0f), cp.y + padTop + ShdS(46.0f)), theme::kAmber, statBuf);
            rdl->AddText(ImVec2(cp.x + ShdS(16.0f), cp.y + padTop + ShdS(69.0f)), theme::kTextMuted, uBrief.c_str());

            // Action button / status pill on right
            ImVec2 bMin(cMax.x - btnW - ShdS(16.0f), std::floor(cp.y + (ch - btnH) * 0.5f));
            ImVec2 bMax(bMin.x + btnW, bMin.y + btnH);
            if (equipped) {
                DrawAlignedPill(rdl, bMin.x + (btnW - CalcPillWidth(equippedLbl)) * 0.5f,
                                cp.y + ch * 0.5f, equippedLbl,
                                GlassCol(46, 204, 113, 0.90f), theme::kGreen, theme::kTextDark);
            } else {
                const bool btnEnabled = canCtrl && unlocked;
                ImGui::SetCursorScreenPos(bMin);
                if (!btnEnabled) ImGui::BeginDisabled();
                const bool bHov = btnEnabled && ImGui::IsMouseHoveringRect(bMin, bMax);
                if (bHov) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
                if (ImGui::Button(unlocked ? equipLbl : lockedLbl, ImVec2(btnW, btnH))) {
                    SendUltAction(state, nowSec, sendCmd, gun->idx, s);
                }
                if (bHov) ImGui::PopStyleColor();
                if (!btnEnabled) ImGui::EndDisabled();
            }

            ImGui::SetCursorScreenPos(cp);
            ImGui::Dummy(ImVec2(rw, ch + (s < 2 ? cardGap : 0.0f)));
            ImGui::PopID();
        }
    }

    ImGui::EndChild();

    const float footY = ImGui::GetCursorScreenPos().y + ShdS(6.0f);
    DrawShdPanelFooter(dl, innerLeft, innerRight, footY, state, nowSec,
                       UiTr("[O]/[ESC] 关闭  |  !ult fallback 经典回退  |  切换大招继承原冷却",
                            "[O]/[ESC] Close  |  !ult fallback classic menu  |  Switching keeps cooldown"));
    ImGui::End();
    return backClicked;
}

} // namespace in4
