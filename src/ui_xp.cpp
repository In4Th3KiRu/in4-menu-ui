#include "ui_xp.h"
#include "in4_i18n_in4.h"
#include "in4_net.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace in4 {

namespace {

int g_xpTab = 0; // 0=overview/prestige/HP-AP, 1=11 skills, 2=cosmetics

const char* PrestigeRankLabel(int p) noexcept {
    if (p >= 20) return UiTr("神话", "Mythic");
    if (p >= 10) return UiTr("传说", "Legend");
    if (p >= 5)  return UiTr("战神", "Warlord");
    if (p >= 3)  return UiTr("精英", "Elite");
    if (p >= 1)  return UiTr("新星", "Nova");
    return UiTr("见习", "Rookie");
}

void SendXpAction(AppState& state, double nowSec, SendCmdFn sendCmd, int action, int arg) {
    if (!sendCmd || !state.connected || state.xpVerMismatch) return;
    if (state.pendingXpLock && nowSec < state.pendingXpLockUntil) return;
    std::string cmd = EncodeXpCmd(action, arg);
    if (cmd.empty()) return;
    state.pendingXpLock = true;
    state.pendingXpLockUntil = nowSec + 0.5;
    sendCmd(cmd.c_str());
}

void RenderOverviewTab(const XpCatalog& catalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    const bool canCtrl = state.connected && !state.xpVerMismatch && state.xp.valid && !state.pendingXpLock;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float accentW = std::max(3.0f, ShdS(4.0f));
    const float need = static_cast<float>(std::max(1, state.xp.need));
    const float xpFrac = std::clamp(static_cast<float>(state.xp.xp) / need, 0.0f, 1.0f);
    const bool canPres = canCtrl && state.xp.level >= (catalog.prestigeStep + 1);

    // Top Hero Card: Level, Prestige, XP Bar, Pool, Coins, Prestige Button
    const float heroH = ShdS(134.0f);
    ImVec2 hp = ImGui::GetCursorScreenPos();
    ImVec2 hMax(hp.x + innerW, hp.y + heroH);
    dl->AddRectFilled(hp, hMax, GlassCol(16, 20, 26, 0.30f));
    dl->AddRectFilled(hp, ImVec2(hp.x + accentW, hMax.y), state.xp.level >= catalog.prestigeStep + 1 ? theme::kGreen : theme::kOrange);
    dl->AddRect(hp, hMax, theme::kHairline, 0.0f, 0, 1.0f);

    char lvTitle[96];
    if (state.xp.prestige > 0) std::snprintf(lvTitle, sizeof(lvTitle), "[P%d %s]  P%d LVL. %02d", state.xp.prestige, PrestigeRankLabel(state.xp.prestige), state.xp.prestige, state.xp.level);
    else std::snprintf(lvTitle, sizeof(lvTitle), "[%s]  LVL. %02d", PrestigeRankLabel(0), state.xp.level);
    dl->AddText(ImVec2(hp.x + ShdS(16.0f), hp.y + ShdS(12.0f)), theme::kTextMain, lvTitle);

    char bonusBuf[128];
    std::snprintf(bonusBuf, sizeof(bonusBuf),
                  UiTr("永久经验加成 +%d%%   |   累计击杀 %d   |   经验漏斗池 +%d XP",
                       "Perm XP Bonus +%d%%   |   Total Kills %d   |   XP Pool +%d XP"),
                  state.xp.prestige * 15, state.xp.totalKills, state.xp.pool);
    dl->AddText(ImVec2(hp.x + ShdS(16.0f), hp.y + ShdS(38.0f)), theme::kAmber, bonusBuf);

    // Prestige action button right side
    const char* presLbl = canPres ? UiTr("立即转生 (+1币)", "Prestige (+1 Coin)") : UiTr("需 301 级转生", "Req. Lv.301");
    const float presW = std::max(ShdS(170.0f), ImGui::CalcTextSize(UiTr("立即转生 (+1币)", "Prestige (+1 Coin)")).x + ShdS(28.0f));
    const float presH = ShdS(36.0f);
    ImVec2 pbMin(hMax.x - presW - ShdS(16.0f), hp.y + ShdS(18.0f));
    ImGui::SetCursorScreenPos(pbMin);
    if (!canPres) ImGui::BeginDisabled();
    if (canPres) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kGreen); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(presLbl, ImVec2(presW, presH))) SendXpAction(state, nowSec, sendCmd, 1, 0);
    if (canPres) ImGui::PopStyleColor(2);
    if (!canPres) ImGui::EndDisabled();

    // XP Bar
    const float bx0 = hp.x + ShdS(16.0f);
    const float bx1 = hMax.x - ShdS(16.0f);
    const float by0 = hp.y + ShdS(72.0f);
    const float bh  = std::max(14.0f, ShdS(20.0f));
    dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx1, by0 + bh), GlassCol(10, 14, 18, 0.78f));
    if (xpFrac > 0.001f) dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + (bx1 - bx0) * xpFrac, by0 + bh), theme::kOrange);
    dl->AddRect(ImVec2(bx0, by0), ImVec2(bx1, by0 + bh), theme::kHairline, 0.0f, 0, 1.0f);
    char xpTxt[96];
    std::snprintf(xpTxt, sizeof(xpTxt), "XP: %d / %d (%.1f%%)", state.xp.xp, state.xp.need, xpFrac * 100.0f);
    ImVec2 xts = ImGui::CalcTextSize(xpTxt);
    dl->AddText(ImVec2(bx0 + ShdS(10.0f), std::floor(by0 + (bh - xts.y) * 0.5f)), theme::kTextMain, xpTxt);

    char gapBuf[128];
    if (state.xp.level >= catalog.prestigeStep + 1) {
        std::snprintf(gapBuf, sizeof(gapBuf),
                      UiTr("已满足转生条件！转生后降为 P%d LVL. %02d 并保留全部技能与血甲上限。",
                           "Ready to prestige! Resets to P%d LVL. %02d; keeps all skills & HP/AP caps."),
                      state.xp.prestige + 1, state.xp.level - catalog.prestigeStep);
    } else {
        std::snprintf(gapBuf, sizeof(gapBuf),
                      UiTr("距离下次转生（301级）还差 %d 级  |  当前可用转生币: %d 枚",
                           "%d levels to Prestige (Lv.301)  |  Prestige Coins: %d"),
                      (catalog.prestigeStep + 1 - state.xp.level), state.xp.coins);
    }
    dl->AddText(ImVec2(bx0, hp.y + ShdS(102.0f)), theme::kTextMuted, gapBuf);

    ImGui::SetCursorScreenPos(hp);
    ImGui::Dummy(ImVec2(innerW, heroH + ShdS(12.0f)));

    // Two Stat Upgrade Cards: HP & AP (0..8 -> 100..300, separate 1 coin each)
    const float gap = ShdS(12.0f);
    const float cw = (innerW - gap) * 0.5f;
    const float ch = ShdS(136.0f);

    auto DrawStatCard = [&](int isAp, const char* kicker, const char* title, int tier, int curMax, ImU32 barCol) {
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImVec2 pMax(p.x + cw, p.y + ch);
        const bool maxed = (tier >= catalog.maxStatTier);
        const bool ok = canCtrl && !maxed && state.xp.coins >= 1;
        dl->AddRectFilled(p, pMax, GlassCol(16, 20, 26, 0.28f));
        dl->AddRectFilled(p, ImVec2(p.x + accentW, pMax.y), maxed ? theme::kGreen : barCol);
        dl->AddRect(p, pMax, maxed ? theme::kGreen : theme::kHairline, 0.0f, 0, 1.0f);
        dl->AddText(ImVec2(p.x + ShdS(16.0f), p.y + ShdS(12.0f)), barCol, kicker);
        char tBuf[64];
        std::snprintf(tBuf, sizeof(tBuf), UiTr("%s: %d / 300  (%d/%d 档)", "%s: %d / 300  (Tier %d/%d)"), title, curMax, tier, catalog.maxStatTier);
        dl->AddText(ImVec2(p.x + ShdS(16.0f), p.y + ShdS(36.0f)), theme::kTextMain, tBuf);

        float frac = std::clamp(static_cast<float>(tier) / std::max(1.0f, static_cast<float>(catalog.maxStatTier)), 0.0f, 1.0f);
        float px0 = p.x + ShdS(16.0f), px1 = pMax.x - ShdS(16.0f), py0 = p.y + ShdS(66.0f), ph = std::max(10.0f, ShdS(12.0f));
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px1, py0 + ph), GlassCol(10, 14, 18, 0.78f));
        if (frac > 0.001f) dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + (px1 - px0) * frac, py0 + ph), maxed ? theme::kGreen : barCol);
        dl->AddRect(ImVec2(px0, py0), ImVec2(px1, py0 + ph), theme::kHairline, 0.0f, 0, 1.0f);

        ImGui::SetCursorScreenPos(ImVec2(px0, p.y + ShdS(90.0f)));
        if (!ok) ImGui::BeginDisabled();
        const char* bLbl = maxed ? UiTr("已满级 (300)", "MAXED (300)")
            : (isAp ? UiTr("强化护甲上限 +25 (1币)", "Upgrade Max AP +25 (1 Coin)")
                    : UiTr("强化血量上限 +25 (1币)", "Upgrade Max HP +25 (1 Coin)"));
        ImGui::PushID(isAp ? 302 : 301);
        if (ImGui::Button(bLbl, ImVec2(px1 - px0, ShdS(32.0f)))) SendXpAction(state, nowSec, sendCmd, isAp ? 3 : 2, 0);
        ImGui::PopID();
        if (!ok) ImGui::EndDisabled();

        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(ImVec2(cw, ch));
    };

    DrawStatCard(0, UiTr("VITALITY / 生命强化", "VITALITY"), UiTr("最大血量", "Max HP"), state.xp.hpTier, state.xp.MaxHp(), theme::kRed);
    ImGui::SameLine(0.0f, gap);
    DrawStatCard(1, UiTr("ARMOR / 护甲强化", "ARMOR"), UiTr("最大护甲", "Max AP"), state.xp.apTier, state.xp.MaxAp(), theme::kOrange);

    ImGui::Dummy(ImVec2(innerW, ShdS(10.0f)));
    (void)bodyH;

    // HUD Toggles Row
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("经典左上角 HUD 显示开关：", "Classic Top-Left HUD Toggles:"));
    if (!canCtrl) ImGui::BeginDisabled();
    const bool barOn = state.xp.valid && state.xp.ShowBar();
    const bool logOn = state.xp.valid && state.xp.ShowLog();
    if (barOn) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(barOn ? UiTr("等级与经验条: 开", "Level & XP Bar: ON") : UiTr("等级与经验条: 关", "Level & XP Bar: OFF"), ImVec2(ShdS(180.0f), ShdS(30.0f)))) SendXpAction(state, nowSec, sendCmd, 7, 0);
    if (barOn) ImGui::PopStyleColor(2);

    ImGui::SameLine(0.0f, ShdS(10.0f));
    if (logOn) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(logOn ? UiTr("近期 6 条击杀记录: 开", "Last 6 Kills Log: ON") : UiTr("近期 6 条击杀记录: 关", "Last 6 Kills Log: OFF"), ImVec2(ShdS(200.0f), ShdS(30.0f)))) SendXpAction(state, nowSec, sendCmd, 8, 0);
    if (logOn) ImGui::PopStyleColor(2);
    if (!canCtrl) ImGui::EndDisabled();
}

void RenderSkillsTab(const XpCatalog& catalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    const bool en = IsEnglishUi();
    const bool canCtrl = state.connected && !state.xpVerMismatch && state.xp.valid && !state.pendingXpLock;
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##xp_skills", ImVec2(innerW, bodyH), true);
    ImGui::PopStyleColor();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float gw = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(8.0f);
    const float cw = (gw - gap) * 0.5f;
    const float ch = ShdS(72.0f);
    const float barW = std::max(3.0f, ShdS(4.0f));
    const float btnW = std::max(ShdS(126.0f), ImGui::CalcTextSize(UiTr("购买解锁 (1币)", "Unlock (1 Coin)")).x + ShdS(20.0f));
    const float btnH = ShdS(30.0f);

    for (size_t i = 0; i < catalog.skills.size(); ++i) {
        const XpSkill& sk = catalog.skills[i];
        const bool unlocked = state.xp.valid && state.xp.IsSkillUnlocked(sk.idx);
        const bool enabled  = unlocked && state.xp.IsSkillEnabled(sk.idx);
        const std::string skShort = TranslateIn4Text(sk.shortName, en);
        const std::string skBrief = TranslateIn4Text(sk.brief, en);

        if (i % 2 == 1) ImGui::SameLine(0.0f, gap);
        ImGui::PushID(400 + sk.idx);
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImVec2 pMax(p.x + cw, p.y + ch);

        ImU32 bg  = enabled ? GlassCol(46, 204, 113, 0.13f) : (unlocked ? GlassCol(16, 20, 26, 0.28f) : GlassCol(245, 130, 31, 0.06f));
        ImU32 bdr = enabled ? theme::kGreen : (unlocked ? theme::kHairline : IM_COL32(245, 130, 31, 155));
        dl->AddRectFilled(p, pMax, bg);
        dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), bdr);
        dl->AddRect(p, pMax, bdr, 0.0f, 0, enabled ? std::max(1.3f, ShdS(1.3f)) : 1.0f);

        dl->AddText(ImVec2(p.x + ShdS(14.0f), p.y + ShdS(11.0f)), unlocked ? theme::kTextMain : theme::kAmber, skShort.c_str());
        dl->AddText(ImVec2(p.x + ShdS(14.0f), p.y + ShdS(38.0f)), theme::kTextMuted, skBrief.c_str());

        ImVec2 bMin(pMax.x - btnW - ShdS(12.0f), std::floor(p.y + (ch - btnH) * 0.5f));
        ImGui::SetCursorScreenPos(bMin);
        const bool ok = canCtrl && (unlocked || state.xp.coins >= 1);
        if (!ok) ImGui::BeginDisabled();
        const char* bLbl = !unlocked ? UiTr("购买解锁 (1币)", "Unlock (1 Coin)")
            : (enabled ? UiTr("已启用 · 点击关", "ON · Click Off") : UiTr("已关闭 · 点击开", "OFF · Click On"));
        const bool pushOn = enabled;
        if (pushOn) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kGreen); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        if (ImGui::Button(bLbl, ImVec2(btnW, btnH))) {
            SendXpAction(state, nowSec, sendCmd, unlocked ? 5 : 4, sk.idx);
        }
        if (pushOn) ImGui::PopStyleColor(2);
        if (!ok) ImGui::EndDisabled();

        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(ImVec2(cw, ch));
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void RenderCosmeticsTab(const XpCatalog& catalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    const bool canCtrl = state.connected && !state.xpVerMismatch && state.xp.valid && !state.pendingXpLock;
    const bool isP1 = state.xp.prestige >= 1;
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##xp_cos", ImVec2(innerW, bodyH), true);
    ImGui::PopStyleColor();

    const float aw = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(8.0f);

    const bool en = IsEnglishUi();
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("聊天转生称号前缀（需 P1+ 生效）：", "Chat Prestige Tag Prefix (Requires P1+):"));
    const bool tagOk = canCtrl && isP1;
    if (!tagOk) ImGui::BeginDisabled();
    const bool tagOn = state.xp.valid && state.xp.ShowTag();
    if (tagOn && isP1) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(tagOn ? UiTr("聊天转生称号: 开", "Chat Prestige Tag: ON") : UiTr("聊天转生称号: 关", "Chat Prestige Tag: OFF"), ImVec2(ShdS(190.0f), ShdS(32.0f)))) SendXpAction(state, nowSec, sendCmd, 6, 0);
    if (tagOn && isP1) ImGui::PopStyleColor(2);
    if (!tagOk) ImGui::EndDisabled();

    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("武器觉醒光环模式：", "Weapon Awakening Aura Mode:"));
    const char* gNames[3] = { UiTr("关闭光环", "Aura Off"), UiTr("随武器觉醒色", "Follow AW Rank"), UiTr("五觉 RGB 幻彩", "AW5 RGB Cycle") };
    const float gw = std::floor((aw - gap * 2.0f) / 3.0f);
    if (!canCtrl) ImGui::BeginDisabled();
    for (int g = 0; g < 3; ++g) {
        if (g > 0) ImGui::SameLine(0.0f, gap);
        const bool sel = (state.xp.valid && state.xp.gearStyle == g);
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        if (ImGui::Button(gNames[g], ImVec2(gw, ShdS(34.0f)))) SendXpAction(state, nowSec, sendCmd, 9, g);
        if (sel) ImGui::PopStyleColor(2);
    }
    if (!canCtrl) ImGui::EndDisabled();

    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("人物外观光环（完成 1 次转生 P1+ 解锁）：", "Player Glow Aura (Requires Prestige 1+):"));
    const float cellW = std::floor((aw - gap * 2.0f) / 3.0f);
    for (int a = 0; a < static_cast<int>(catalog.auras.size()); ++a) {
        if (a % 3 != 0) ImGui::SameLine(0.0f, gap);
        const bool allowed = canCtrl && (a == 0 || isP1);
        const bool sel = (state.xp.valid && state.xp.auraStyle == a);
        const std::string aName = TranslateIn4Text(catalog.auras[a], en);
        if (!allowed) ImGui::BeginDisabled();
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kGreen); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        if (ImGui::Button(aName.c_str(), ImVec2(cellW, ShdS(38.0f)))) SendXpAction(state, nowSec, sendCmd, 10, a);
        if (sel) ImGui::PopStyleColor(2);
        if (!allowed) ImGui::EndDisabled();
    }

    ImGui::EndChild();
}

} // namespace

bool RenderXpPanel(const XpCatalog& catalog,
                   AppState& state,
                   double nowSec,
                   SendCmdFn sendCmd,
                   bool* requestClose,
                   unsigned int blurTexId) {
    if (state.pendingXpLock && nowSec >= state.pendingXpLockUntil) {
        state.pendingXpLock = false;
    }

    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    if (!BeginShdGlassWindow("##in4_xp_terminal", blurTexId, wx, wy, ww, wh)) {
        ImGui::End();
        return false;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    const char* pillTxt = !state.connected ? UiTr("等待握手", "Awaiting Handshake")
        : (state.xpVerMismatch ? UiTr("图鉴版本不匹配", "Catalog Mismatch")
        : (state.xp.valid ? UiTr("桥接已连接 v5", "Bridge Connected v5") : UiTr("已连接 · 等待同步", "Connected · Syncing")));
    ImU32 pillBg  = !state.connected ? GlassCol(245, 130, 31, 0.20f)
        : (state.xpVerMismatch ? GlassCol(255, 90, 82, 0.22f)
        : (state.xp.valid ? GlassCol(46, 204, 113, 0.90f) : GlassCol(245, 130, 31, 0.20f)));
    ImU32 pillBdr = !state.connected ? theme::kOrange
        : (state.xpVerMismatch ? theme::kRed : (state.xp.valid ? theme::kGreen : theme::kOrange));
    ImU32 pillCol = (!state.connected || !state.xp.valid) ? theme::kAmber
        : (state.xpVerMismatch ? theme::kRed : theme::kTextDark);

    char coinBadge[48];
    if (state.xp.valid) std::snprintf(coinBadge, sizeof(coinBadge), UiTr("转生币: %d 枚", "Coins: %d"), state.xp.coins);
    else std::snprintf(coinBadge, sizeof(coinBadge), UiTr("转生币: ---", "Coins: ---"));

    bool backClicked = DrawShdPanelHeader(dl, innerLeft, innerRight, ImGui::GetCursorScreenPos().y,
                                          "SHD // LEVEL & PRESTIGE", UiTr("经验值与转生", "XP & Prestige"),
                                          true,
                                          pillTxt, pillBg, pillBdr, pillCol,
                                          coinBadge, theme::kAmber,
                                          requestClose);

    // 3 Underline Tabs
    const float tabY = ImGui::GetCursorScreenPos().y;
    const float tabH = ShdS(30.0f);
    float tabX = innerLeft;
    const char* tabNames[3] = { UiTr("等级与转生", "Level & Prestige"), UiTr("转生技能 (11 项)", "Skills (11)"), UiTr("称号与光环", "Tag & Auras") };
    for (int t = 0; t < 3; ++t) {
        const bool active = (g_xpTab == t);
        ImVec2 ts = ImGui::CalcTextSize(tabNames[t]);
        const float tw = ts.x + ShdS(28.0f);
        ImGui::SetCursorScreenPos(ImVec2(tabX, tabY));
        ImGui::PushID(950 + t);
        bool clicked = ImGui::InvisibleButton("##xptab", ImVec2(tw, tabH));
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
        if (clicked) g_xpTab = t;
        tabX += tw + ShdS(4.0f);
    }
    dl->AddLine(ImVec2(innerLeft, tabY + tabH), ImVec2(innerRight, tabY + tabH), theme::kHairline, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerLeft, tabY + tabH + ShdS(10.0f)));

    const float footerH = ShdS(38.0f);
    const float bodyH = std::max(ShdS(180.0f), ImGui::GetContentRegionAvail().y - footerH);

    if (g_xpTab == 0) RenderOverviewTab(catalog, state, nowSec, sendCmd, innerW, bodyH);
    else if (g_xpTab == 1) RenderSkillsTab(catalog, state, nowSec, sendCmd, innerW, bodyH);
    else RenderCosmeticsTab(catalog, state, nowSec, sendCmd, innerW, bodyH);

    const float footY = ImGui::GetCursorScreenPos().y + ShdS(6.0f);
    DrawShdPanelFooter(dl, innerLeft, innerRight, footY, state, nowSec,
                       UiTr("[O]/[ESC] 关闭  |  !xp fallback 经典回退  |  每 300 级可转生 +1 枚转生币",
                            "[O]/[ESC] Close  |  !xp fallback classic menu  |  +1 Coin every 300 levels"));
    ImGui::End();
    return backClicked;
}

} // namespace in4
