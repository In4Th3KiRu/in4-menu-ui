#include "ui_wm.h"
#include "in4_net.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace in4 {

namespace {

int g_wmTab = 0; // 0=18 skills, 1=!fx settings, 2=!record

int NeedKills(int lv) noexcept {
    return 3 + (lv / 10) * 2;
}

std::string FormatShortNum(int n) {
    char buf[32];
    if (n >= 1000000) std::snprintf(buf, sizeof(buf), "%.1fM", n / 1000000.0);
    else if (n >= 10000) std::snprintf(buf, sizeof(buf), "%.1fK", n / 1000.0);
    else std::snprintf(buf, sizeof(buf), "%d", n);
    return buf;
}

void SendWmAction(AppState& state, double nowSec, SendCmdFn sendCmd, int action, int arg) {
    if (!sendCmd || !state.connected || state.wmVerMismatch) return;
    if (state.pendingWmLock && nowSec < state.pendingWmLockUntil) return;
    std::string cmd = EncodeWmCmd(action, arg);
    if (cmd.empty()) return;
    state.pendingWmLock = true;
    state.pendingWmLockUntil = nowSec + 0.5;
    sendCmd(cmd.c_str());
}

void RenderSkillsTab(const WmCatalog& catalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    const bool canCtrl = state.connected && !state.wmVerMismatch && state.wm.valid && !state.pendingWmLock;
    const bool panelOn = state.wm.valid && state.wm.IsPanelOn();
    const bool feedOn  = state.wm.valid && state.wm.IsFeedOn();
    const float barH = ShdS(28.0f);

    if (!canCtrl) ImGui::BeginDisabled();
    const char* pLbl = panelOn ? "武器面板 HUD: 开" : "武器面板 HUD: 关";
    const float pW = std::max(ShdS(148.0f), ImGui::CalcTextSize("武器面板 HUD: 关").x + ShdS(22.0f));
    if (panelOn) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(pLbl, ImVec2(pW, barH))) SendWmAction(state, nowSec, sendCmd, 1, 0);
    if (panelOn) ImGui::PopStyleColor(2);

    ImGui::SameLine(0.0f, ShdS(8.0f));
    const char* fLbl = feedOn ? "击杀连杀提示: 开" : "击杀连杀提示: 关";
    const float fW = std::max(ShdS(148.0f), ImGui::CalcTextSize("击杀连杀提示: 关").x + ShdS(22.0f));
    if (feedOn) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(fLbl, ImVec2(fW, barH))) SendWmAction(state, nowSec, sendCmd, 2, 0);
    if (feedOn) ImGui::PopStyleColor(2);
    if (!canCtrl) ImGui::EndDisabled();

    int maxCount = 0;
    for (int i = 0; i < kWmSkillCount; ++i) {
        if (state.wm.valid && state.wm.lv[i] >= 100) ++maxCount;
    }
    char sumBuf[128];
    std::snprintf(sumBuf, sizeof(sumBuf), "满级 %d/18  |  本图击杀 %d  |  专精击杀 %d  |  连杀 %d (最高 %d)",
                  maxCount, state.wm.total, state.wm.credited, state.wm.chain, state.wm.best);
    ImGui::SameLine(0.0f, ShdS(16.0f));
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", sumBuf);

    const float gridH = std::max(ShdS(160.0f), bodyH - barH - ShdS(10.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##wm_skills_grid", ImVec2(innerW, gridH), true);
    ImGui::PopStyleColor();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float gw = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(8.0f);
    const int cols = 2;
    const float cw = (gw - gap) * 0.5f;
    const float ch = ShdS(70.0f);
    const float barW = std::max(3.0f, ShdS(3.0f));

    for (size_t i = 0; i < catalog.skills.size(); ++i) {
        const WmSkill& sk = catalog.skills[i];
        const int lv = state.wm.valid ? state.wm.lv[sk.idx] : 0;
        const int pr = state.wm.valid ? state.wm.prog[sk.idx] : 0;
        const bool isHeld = (state.wm.valid && state.wm.curGroup == sk.idx);
        const bool isMax  = (lv >= 100);
        const int need = isMax ? 1 : std::max(1, NeedKills(lv));
        const float frac = isMax ? 1.0f : std::clamp(static_cast<float>(pr) / static_cast<float>(need), 0.0f, 1.0f);

        if (i % cols == 1) ImGui::SameLine(0.0f, gap);
        ImVec2 cp = ImGui::GetCursorScreenPos();
        ImVec2 cMax(cp.x + cw, cp.y + ch);

        ImU32 bg  = isHeld ? GlassCol(46, 204, 113, 0.14f) : (isMax ? GlassCol(245, 130, 31, 0.11f) : GlassCol(16, 20, 26, 0.24f));
        ImU32 bdr = isHeld ? theme::kGreen : (isMax ? theme::kOrange : theme::kHairline);
        dl->AddRectFilled(cp, cMax, bg);
        dl->AddRectFilled(cp, ImVec2(cp.x + barW, cMax.y), bdr);
        dl->AddRect(cp, cMax, bdr, 0.0f, 0, isHeld ? std::max(1.4f, ShdS(1.4f)) : 1.0f);

        char title[96];
        std::snprintf(title, sizeof(title), "%02d. %s%s", sk.idx + 1, sk.name.c_str(), isHeld ? "  [手持]" : "");
        dl->AddText(ImVec2(cp.x + ShdS(11.0f), cp.y + ShdS(6.0f)),
                    isHeld ? theme::kGreen : theme::kTextMain, title);

        char lvTxt[48];
        if (isMax) std::snprintf(lvTxt, sizeof(lvTxt), "Lv.100 满级");
        else std::snprintf(lvTxt, sizeof(lvTxt), "Lv.%d  (%d/%d)", lv, pr, need);
        ImVec2 ls = ImGui::CalcTextSize(lvTxt);
        dl->AddText(ImVec2(cMax.x - ls.x - ShdS(10.0f), cp.y + ShdS(6.0f)),
                    isMax ? theme::kGreen : theme::kAmber, lvTxt);

        // Progress bar
        const float px0 = cp.x + ShdS(11.0f);
        const float px1 = cMax.x - ShdS(10.0f);
        const float py0 = cp.y + ShdS(28.0f);
        const float ph  = std::max(5.0f, ShdS(7.0f));
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px1, py0 + ph), GlassCol(10, 14, 18, 0.72f));
        if (frac > 0.001f) {
            dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + (px1 - px0) * frac, py0 + ph),
                              isMax ? theme::kGreen : theme::kOrange);
        }

        // Clipped detail line
        dl->PushClipRect(ImVec2(cp.x + ShdS(11.0f), cp.y + ShdS(40.0f)), ImVec2(cMax.x - ShdS(10.0f), cMax.y - ShdS(4.0f)), true);
        dl->AddText(ImVec2(cp.x + ShdS(11.0f), cp.y + ShdS(42.0f)), theme::kTextMuted, sk.detail.c_str());
        dl->PopClipRect();

        ImGui::Dummy(ImVec2(cw, ch));
    }
    ImGui::EndChild();
}

void RenderFxTab(const WmCatalog& catalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    const bool canCtrl = state.connected && !state.wmVerMismatch && state.wm.valid && !state.pendingWmLock;
    const bool fxOn = state.wm.valid && state.wm.IsFxOn();
    const float barH = ShdS(28.0f);

    if (!canCtrl) ImGui::BeginDisabled();

    const char* masterLbl = fxOn ? "个人特效总开关: 开" : "个人特效总开关: 关";
    const float mW = std::max(ShdS(160.0f), ImGui::CalcTextSize("个人特效总开关: 关").x + ShdS(24.0f));
    if (fxOn) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(masterLbl, ImVec2(mW, barH))) SendWmAction(state, nowSec, sendCmd, 3, 0);
    if (fxOn) ImGui::PopStyleColor(2);

    ImGui::SameLine(0.0f, ShdS(12.0f));
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "档位:");
    for (int m = 0; m < 4 && m < static_cast<int>(catalog.fxPresets.size()); ++m) {
        ImGui::SameLine(0.0f, ShdS(4.0f));
        const bool sel = (state.wm.valid && state.wm.fxMode == m);
        const float bw = std::max(ShdS(58.0f), ImGui::CalcTextSize(catalog.fxPresets[m].c_str()).x + ShdS(18.0f));
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        if (ImGui::Button(catalog.fxPresets[m].c_str(), ImVec2(bw, barH))) SendWmAction(state, nowSec, sendCmd, 4, m);
        if (sel) ImGui::PopStyleColor(2);
    }

    const char* rstLbl = "恢复默认";
    const float rstW = std::max(ShdS(88.0f), ImGui::CalcTextSize(rstLbl).x + ShdS(20.0f));
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + ShdS(8.0f), innerW - rstW));
    if (ImGui::Button(rstLbl, ImVec2(rstW, barH))) SendWmAction(state, nowSec, sendCmd, 8, 0);

    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##wm_fx_body", ImVec2(innerW, std::max(ShdS(160.0f), bodyH - barH - ShdS(10.0f))), true);
    ImGui::PopStyleColor();

    // Skin selector row
    ImGui::TextColored(ImColor(theme::kAmber).Value, "五觉光环外观（未达到额外觉醒点要求的武器自动回退彩虹渐变）：");
    const float availW = ImGui::GetContentRegionAvail().x;
    const float sGap = ShdS(6.0f);
    const float sW = std::floor((availW - sGap * 5.0f) / 6.0f);
    for (int c = 0; c < 6 && c < static_cast<int>(catalog.fxSkins.size()); ++c) {
        if (c > 0) ImGui::SameLine(0.0f, sGap);
        const bool sel = (state.wm.valid && state.wm.fxColor == c);
        char sLbl[64];
        if (catalog.fxUnlock[c] > 0) std::snprintf(sLbl, sizeof(sLbl), "%s (+%dK)", catalog.fxSkins[c].c_str(), catalog.fxUnlock[c] / 1000);
        else std::snprintf(sLbl, sizeof(sLbl), "%s", catalog.fxSkins[c].c_str());
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        if (ImGui::Button(sLbl, ImVec2(sW, ShdS(32.0f)))) SendWmAction(state, nowSec, sendCmd, 5, c);
        if (sel) ImGui::PopStyleColor(2);
    }

    ImGui::Dummy(ImVec2(availW, ShdS(6.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(availW, ShdS(4.0f)));

    // 3 classic visual toggles (modeFX)
    ImGui::TextColored(ImColor(theme::kAmber).Value, "武器光效开关：");
    const char* mfxNames[3] = { "彩色弹道", "近战刀光", "枪口闪光" };
    const float mw = std::floor((availW - sGap * 2.0f) / 3.0f);
    for (int b = 0; b < 3; ++b) {
        if (b > 0) ImGui::SameLine(0.0f, sGap);
        const bool on = state.wm.valid && state.wm.IsModeFxOn(b);
        char tLbl[64];
        std::snprintf(tLbl, sizeof(tLbl), "%s: %s", mfxNames[b], on ? "开" : "关");
        if (on) { ImGui::PushStyleColor(ImGuiCol_Button, GlassCol(46, 204, 113, 0.85f)); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        if (ImGui::Button(tLbl, ImVec2(mw, ShdS(30.0f)))) SendWmAction(state, nowSec, sendCmd, 7, b);
        if (on) ImGui::PopStyleColor(2);
    }

    ImGui::Dummy(ImVec2(availW, ShdS(6.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(availW, ShdS(4.0f)));

    // 19 independent FX mask toggles in a crisp 4-column grid
    ImGui::TextColored(ImColor(theme::kAmber).Value, "战斗反馈细分开关（19 项）：");
    const int cols = 4;
    const float tw = std::floor((availW - sGap * (cols - 1)) / cols);
    const float th = ShdS(32.0f);
    for (int b = 0; b < 19 && b < static_cast<int>(catalog.fxLabels.size()); ++b) {
        if (b % cols != 0) ImGui::SameLine(0.0f, sGap);
        const bool on = state.wm.valid && state.wm.IsFxBitOn(b);
        char bLbl[64];
        std::snprintf(bLbl, sizeof(bLbl), "%s [%s]", catalog.fxLabels[b].c_str(), on ? "开" : "关");
        if (on) { ImGui::PushStyleColor(ImGuiCol_Button, GlassCol(245, 130, 31, 0.30f)); }
        ImGui::PushID(500 + b);
        if (ImGui::Button(bLbl, ImVec2(tw, th))) SendWmAction(state, nowSec, sendCmd, 6, b);
        ImGui::PopID();
        if (on) { ImGui::PopStyleColor(); }
    }

    ImGui::EndChild();
    if (!canCtrl) ImGui::EndDisabled();
}

void RenderRecordTab(const WmCatalog& catalog, const AppState& state, float innerW, float bodyH) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float gap = ShdS(10.0f);
    const float statH = ShdS(74.0f);
    const float sw = (innerW - gap * 4.0f) / 5.0f;

    struct StatCard { const char* kicker; std::string val; };
    const std::string fastStr = state.wm.fastest > 0 ? (std::to_string(state.wm.fastest) + " ms") : "暂无";
    const StatCard cards[5] = {
        { "BEST STREAK / 最高连杀", std::to_string(state.wm.best) },
        { "TOP MULTI / 最高瞬杀",   std::to_string(state.wm.topMulti) },
        { "MAX HIT / 单击最高",     FormatShortNum(state.wm.single) },
        { "PEAK DPS / 最高秒伤",    FormatShortNum(state.wm.dps) },
        { "MYTHIC CLEAR / 最快击杀", fastStr },
    };

    for (int i = 0; i < 5; ++i) {
        if (i > 0) ImGui::SameLine(0.0f, gap);
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImVec2 pMax(p.x + sw, p.y + statH);
        dl->AddRectFilled(p, pMax, GlassCol(16, 20, 26, 0.28f));
        dl->AddRectFilled(p, ImVec2(p.x + std::max(3.0f, ShdS(3.0f)), pMax.y), theme::kOrange);
        dl->AddRect(p, pMax, theme::kHairline, 0.0f, 0, 1.0f);
        dl->AddText(ImVec2(p.x + ShdS(11.0f), p.y + ShdS(10.0f)), theme::kTextMuted, cards[i].kicker);
        dl->AddText(ImVec2(p.x + ShdS(11.0f), p.y + ShdS(34.0f)), theme::kAmber, cards[i].val.c_str());
        ImGui::Dummy(ImVec2(sw, statH));
    }

    ImGui::Dummy(ImVec2(innerW, ShdS(6.0f)));
    char sess[128];
    std::snprintf(sess, sizeof(sess), "本图在线击杀: %d   |   专精有效击杀: %d   |   当前连杀: %d",
                  state.wm.total, state.wm.credited, state.wm.chain);
    ImGui::TextColored(ImColor(theme::kTextMain).Value, "%s", sess);

    const float listH = std::max(ShdS(140.0f), bodyH - statH - ShdS(44.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##wm_rec_guns", ImVec2(innerW, listH), true);
    ImGui::PopStyleColor();

    ImDrawList* ldl = ImGui::GetWindowDrawList();
    const float lw = ImGui::GetContentRegionAvail().x;
    const float cGap = ShdS(8.0f);
    const float cw = (lw - cGap) * 0.5f;
    const float ch = ShdS(48.0f);

    for (int j = 0; j < kAwGunCount && j < static_cast<int>(catalog.gunNames.size()); ++j) {
        if (j % 2 == 1) ImGui::SameLine(0.0f, cGap);
        const int kl = state.wm.valid ? state.wm.kills[j] : 0;
        const char* title = "成长中";
        int nextThr = catalog.thresholds[0];
        for (int t = 0; t < 6; ++t) {
            if (kl >= catalog.thresholds[t]) {
                title = catalog.milestones[t].c_str();
                nextThr = (t < 5) ? catalog.thresholds[t + 1] : catalog.thresholds[5];
            }
        }
        float frac = (kl >= catalog.thresholds[5]) ? 1.0f : std::clamp(static_cast<float>(kl) / std::max(1.0f, static_cast<float>(nextThr)), 0.0f, 1.0f);

        ImVec2 cp = ImGui::GetCursorScreenPos();
        ImVec2 cMax(cp.x + cw, cp.y + ch);
        ldl->AddRectFilled(cp, cMax, GlassCol(16, 20, 26, 0.22f));
        ldl->AddRectFilled(cp, ImVec2(cp.x + std::max(3.0f, ShdS(3.0f)), cMax.y), kl >= 10000 ? theme::kAmber : theme::kHairline);
        ldl->AddRect(cp, cMax, theme::kHairline, 0.0f, 0, 1.0f);

        ldl->AddText(ImVec2(cp.x + ShdS(10.0f), cp.y + ShdS(6.0f)), theme::kTextMain, catalog.gunNames[j].c_str());
        char rightBuf[64];
        std::snprintf(rightBuf, sizeof(rightBuf), "%s · %s 杀", title, FormatShortNum(kl).c_str());
        ImVec2 rs = ImGui::CalcTextSize(rightBuf);
        ldl->AddText(ImVec2(cMax.x - rs.x - ShdS(10.0f), cp.y + ShdS(6.0f)),
                     kl >= 10000 ? theme::kAmber : (kl >= 100 ? theme::kGreen : theme::kTextMuted), rightBuf);

        const float px0 = cp.x + ShdS(10.0f);
        const float px1 = cMax.x - ShdS(10.0f);
        const float py0 = cp.y + ShdS(31.0f);
        const float ph  = std::max(4.0f, ShdS(6.0f));
        ldl->AddRectFilled(ImVec2(px0, py0), ImVec2(px1, py0 + ph), GlassCol(10, 14, 18, 0.72f));
        if (frac > 0.001f) {
            ldl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + (px1 - px0) * frac, py0 + ph),
                               kl >= 10000 ? theme::kGreen : theme::kOrange);
        }
        ImGui::Dummy(ImVec2(cw, ch));
    }
    ImGui::EndChild();
}

} // namespace

void SetWmPanelTab(int tab) {
    if (tab >= 0 && tab <= 2) g_wmTab = tab;
}

bool RenderWmPanel(const WmCatalog& catalog,
                   AppState& state,
                   double nowSec,
                   SendCmdFn sendCmd,
                   bool* requestClose,
                   unsigned int blurTexId) {
    if (state.pendingWmLock && nowSec >= state.pendingWmLockUntil) {
        state.pendingWmLock = false;
    }

    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    if (!BeginShdGlassWindow("##in4_wm_terminal", blurTexId, wx, wy, ww, wh)) {
        ImGui::End();
        return false;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    const char* pillTxt = !state.connected ? "等待握手"
        : (state.wmVerMismatch ? "图鉴版本不匹配"
        : (state.wm.valid ? "桥接已连接 v4" : "已连接 · 等待同步"));
    ImU32 pillBg  = !state.connected ? GlassCol(245, 130, 31, 0.20f)
        : (state.wmVerMismatch ? GlassCol(255, 90, 82, 0.22f)
        : (state.wm.valid ? GlassCol(46, 204, 113, 0.90f) : GlassCol(245, 130, 31, 0.20f)));
    ImU32 pillBdr = !state.connected ? theme::kOrange
        : (state.wmVerMismatch ? theme::kRed : (state.wm.valid ? theme::kGreen : theme::kOrange));
    ImU32 pillCol = (!state.connected || !state.wm.valid) ? theme::kAmber
        : (state.wmVerMismatch ? theme::kRed : theme::kTextDark);

    std::string heldBadge = "手持分组: 未识别";
    if (state.wm.valid && state.wm.curGroup >= 0 && state.wm.curGroup < static_cast<int>(catalog.skills.size())) {
        heldBadge = "手持分组: " + catalog.skills[state.wm.curGroup].name;
    }

    bool backClicked = DrawShdPanelHeader(dl, innerLeft, innerRight, ImGui::GetCursorScreenPos().y,
                                          "SHD // WEAPON MASTERY & FX", "武器专精 & 纪录",
                                          true,
                                          pillTxt, pillBg, pillBdr, pillCol,
                                          heldBadge.c_str(), theme::kAmber,
                                          requestClose);

    // 3 Underline Tabs
    const float tabY = ImGui::GetCursorScreenPos().y;
    const float tabH = ShdS(30.0f);
    float tabX = innerLeft;
    const char* tabNames[3] = { "专精进度 (18 组)", "特效设置 (!fx)", "个人战绩 (!record)" };
    for (int t = 0; t < 3; ++t) {
        const bool active = (g_wmTab == t);
        ImVec2 ts = ImGui::CalcTextSize(tabNames[t]);
        const float tw = ts.x + ShdS(28.0f);
        ImGui::SetCursorScreenPos(ImVec2(tabX, tabY));
        ImGui::PushID(900 + t);
        bool clicked = ImGui::InvisibleButton("##wmtab", ImVec2(tw, tabH));
        bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        if (active) {
            dl->AddRectFilled(ImVec2(tabX, tabY), ImVec2(tabX + tw, tabY + tabH), GlassCol(245, 130, 31, 0.14f));
            dl->AddLine(ImVec2(tabX, tabY + tabH - 1.0f), ImVec2(tabX + tw, tabY + tabH - 1.0f), theme::kOrange, std::max(2.0f, ShdS(2.0f)));
        } else if (hovered) {
            dl->AddRectFilled(ImVec2(tabX, tabY), ImVec2(tabX + tw, tabY + tabH), GlassCol(255, 255, 255, 0.06f));
        }
        dl->AddText(ImVec2(tabX + ShdS(14.0f), std::floor(tabY + (tabH - ts.y) * 0.5f)),
                    active ? theme::kOrange : (hovered ? theme::kTextMain : theme::kTextMuted), tabNames[t]);
        if (clicked) g_wmTab = t;
        tabX += tw + ShdS(4.0f);
    }
    dl->AddLine(ImVec2(innerLeft, tabY + tabH), ImVec2(innerRight, tabY + tabH), theme::kHairline, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerLeft, tabY + tabH + ShdS(10.0f)));

    const float footerH = ShdS(38.0f);
    const float bodyH = std::max(ShdS(180.0f), ImGui::GetContentRegionAvail().y - footerH);

    if (g_wmTab == 0) RenderSkillsTab(catalog, state, nowSec, sendCmd, innerW, bodyH);
    else if (g_wmTab == 1) RenderFxTab(catalog, state, nowSec, sendCmd, innerW, bodyH);
    else RenderRecordTab(catalog, state, innerW, bodyH);

    const float footY = ImGui::GetCursorScreenPos().y + ShdS(6.0f);
    DrawShdPanelFooter(dl, innerLeft, innerRight, footY, state, nowSec,
                       "[O]/[ESC] 关闭  |  !wm / !fx / !record 直达  |  !wm fallback 经典回退");
    ImGui::End();
    return backClicked;
}

} // namespace in4
