#include "ui_farm.h"
#include "in4_i18n_in4.h"
#include "in4_net.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>

namespace in4 {

namespace {

int    g_farmTab = 0;       // 0=overview/events, 1=15 opts, 2=difficulty, 3=50 traits, 4=player data, 5=wm & aw editor
int    g_traitCat = 0;      // 0=all, 1=1..14, 2=15..22, 3=23..30, 4=31..36, 5=37..45, 6=46..50
char   g_traitSearch[64] = "";
double g_farmSayCooldown = 0.0;
double g_clearConfirmUntil = 0.0;
double g_sweepConfirmUntil = 0.0;
double g_cdNowConfirmUntil = 0.0;
double g_padmCooldown = 0.0;

// Shared player picker & live editor state
int    g_wmTargetSlot = 0;       // 0 = all online players, 1..32 = specific player slot
int    g_lastInspectedSlot = -1;
int    g_dataSyncSlot = -1;
int    g_wmSyncSlot = -1;
double g_inspectRetryAt = 0.0;
int    g_editLevel = 1;
int    g_editPrestige = 0;
int    g_editXpAdd = 100000;
int    g_editCoins = 0;
int    g_editMoney = 200000;
int    g_editMoneyAdd = 100000;
double g_xpResetConfirmUntil = 0.0;

int    g_wmSelectedGrp = 0;      // 0..17 weapon mastery group index
int    g_editWmLv = 100;         // 0..100
double g_wmGrpConfirmUntil = 0.0;
double g_wmAllConfirmUntil = 0.0;

int    g_awSelectedGun = 0;      // 0..27 weapon awakening gun index
double g_awAllZeroConfirmUntil = 0.0;
double g_ultStopConfirmUntil = 0.0;

bool ContainsCI(const std::string& hay, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    std::string h = hay, q = needle;
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return h.find(q) != std::string::npos;
}

const char* ModeLabel(const FarmSnapshot& fm) noexcept {
    if (!fm.ready) return UiTr("本图禁用", "Disabled");
    if (fm.mode == 0) return UiTr("已暂停", "Paused");
    if (fm.mode == 1) return UiTr("低负载", "Low Load");
    if (fm.mode == 2) return UiTr("标准", "Standard");
    return UiTr("狂潮", "Frenzy");
}

void SendFarmAction(AppState& state, double nowSec, SendCmdFn sendCmd, int action, int arg) {
    if (!sendCmd || !state.IsAdmin()) return;
    if (state.pendingFarmLock && nowSec < state.pendingFarmLockUntil) return;
    std::string cmd = EncodeFarmCmd(action, arg);
    if (cmd.empty()) return;
    state.pendingFarmLock = true;
    state.pendingFarmLockUntil = nowSec + 0.5;
    sendCmd(cmd.c_str());
}

void FireSayAdmin(AppState& state, double nowSec, SendCmdFn sendCmd, const char* sayText) {
    if (!sendCmd || !state.IsAdmin() || nowSec < g_farmSayCooldown) return;
    g_farmSayCooldown = nowSec + 0.30;
    std::string cmd = std::string("say ") + sayText;
    sendCmd(cmd.c_str());
    state.toast.active = true;
    state.toast.isError = false;
    state.toast.isWarn = false;
    state.toast.text = std::string(UiTr("已执行: ", "Executed: ")) + sayText;
    state.toast.expireAt = nowSec + 3.0;
}

void RenderOverviewTab(const FarmCatalog& catalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    const FarmSnapshot& fm = state.farm;
    const bool canCtrl = state.connected && fm.valid && !state.pendingFarmLock;
    ImGui::BeginChild("##farm_overview_body", ImVec2(innerW, bodyH), false);
    const float aw = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float gap = ShdS(8.0f);
    const float barW = std::max(3.0f, ShdS(3.0f));

    const bool en = IsEnglishUi();
    // Mode Selector Row
    ImGui::TextColored(ImColor(theme::kAmber).Value,
                       UiTr("LIGHTFARM MODE / 暗黑怪潮模式（实时状态: %s）", "LIGHTFARM MODE (Live: %s)"),
                       fm.valid ? ModeLabel(fm) : UiTr("等待同步", "Syncing"));
    const char* mNames[4] = { UiTr("暂停 / 关闭", "Pause / Off"), UiTr("低负载", "Low Load"), UiTr("标准模式", "Standard"), UiTr("狂潮模式", "Frenzy") };
    const float mw = std::floor((aw - gap * 3.0f) / 4.0f);
    if (!canCtrl) ImGui::BeginDisabled();
    for (int m = 0; m < 4; ++m) {
        if (m > 0) ImGui::SameLine(0.0f, gap);
        const bool active = fm.valid && fm.mode == m;
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, m == 0 ? theme::kRed : (m == 3 ? theme::kOrange : theme::kGreen));
            ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
        }
        if (ImGui::Button(mNames[m], ImVec2(mw, ShdS(32.0f)))) SendFarmAction(state, nowSec, sendCmd, 1, m);
        if (active) ImGui::PopStyleColor(2);
    }
    if (!canCtrl) ImGui::EndDisabled();

    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    // Live Telemetry Strip (5 compact cards)
    const float statH = ShdS(60.0f);
    const float sw = (aw - gap * 4.0f) / 5.0f;
    char s0[48], s1[48], s2[48], s3[48], s4[48];
    std::snprintf(s0, sizeof(s0), UiTr("%d / %d (跟%d)", "%d / %d (T:%d)"), fm.live, fm.cap, fm.tracked);
    std::snprintf(s1, sizeof(s1), "%d / %d", fm.entCur, fm.entMax);
    std::snprintf(s2, sizeof(s2), UiTr("%d/300 (待%d)", "%d/300 (Q:%d)"), fm.world, fm.bosses);
    std::snprintf(s3, sizeof(s3), "%d | %s", fm.chaos, fm.blood ? UiTr("血月!", "Blood!") : UiTr("常规", "Normal"));
    std::snprintf(s4, sizeof(s4), UiTr("%dms | 补%d 检%d", "%dms | S:%d U:%d"), fm.peakMs, fm.perSpawn, fm.perUpdate);
    struct Kpi { const char* k; const char* v; };
    const Kpi kpis[5] = {
        { UiTr("活怪 / 上限", "Live / Cap"), s0 },
        { UiTr("实体占用", "Entities"), s1 },
        { UiTr("世界BOSS进度", "World Boss"), s2 },
        { UiTr("混沌 / 血月", "Chaos / Blood"), s3 },
        { UiTr("峰值帧 / 负载", "Peak / Load"), s4 },
    };
    for (int i = 0; i < 5; ++i) {
        if (i > 0) ImGui::SameLine(0.0f, gap);
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImVec2 pMax(p.x + sw, p.y + statH);
        dl->AddRectFilled(p, pMax, GlassCol(16, 20, 26, 0.28f));
        dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), theme::kOrange);
        dl->AddRect(p, pMax, theme::kHairline, 0.0f, 0, 1.0f);
        dl->AddText(ImVec2(p.x + ShdS(10.0f), p.y + ShdS(8.0f)), theme::kTextMuted, kpis[i].k);
        dl->AddText(ImVec2(p.x + ShdS(10.0f), p.y + ShdS(30.0f)), theme::kAmber, kpis[i].v);
        ImGui::Dummy(ImVec2(sw, statH));
    }

    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));

    // Director Events (12 total: 8 positive + 4 challenge) in compact 3-column grid
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s",
                       UiTr("DIRECTOR EVENTS / 导演事件控制（点击立即在全图触发，8 项增益 + 4 项挑战）：",
                            "DIRECTOR EVENTS (click to trigger now: 8 buffs + 4 challenges):"));
    if (ImGui::Button(UiTr("开启自动事件 (5~7m)", "Auto Events ON (5-7m)"), ImVec2(ShdS(180.0f), ShdS(28.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!event on");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("暂停自动事件", "Auto Events OFF"), ImVec2(ShdS(136.0f), ShdS(28.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!event off");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("存活精英列表", "Active Elites"), ImVec2(ShdS(136.0f), ShdS(28.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!farm elites");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("词条说明广播", "Broadcast Traits"), ImVec2(ShdS(136.0f), ShdS(28.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!farm traits");

    ImGui::Dummy(ImVec2(aw, ShdS(4.0f)));
    const int evCols = 3;
    const float evW = std::floor((aw - gap * (evCols - 1)) / static_cast<float>(evCols));
    const float evH = ShdS(54.0f);
    for (size_t i = 0; i < catalog.events.size(); ++i) {
        const FarmEventDef& ev = catalog.events[i];
        const std::string evName = TranslateIn4Text(ev.name, en);
        const std::string evDesc = TranslateIn4Text(ev.desc, en);
        if (i % evCols != 0) ImGui::SameLine(0.0f, gap);
        ImGui::PushID(700 + ev.id);
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImVec2 pMax(p.x + evW, p.y + evH);
        bool clicked = ImGui::InvisibleButton("##ev", ImVec2(evW, evH));
        bool hov = ImGui::IsItemHovered();
        const bool isChallenge = (ev.id >= 9);
        ImU32 acc = isChallenge ? theme::kRed
                  : (ev.id == 1 || ev.id == 7 ? theme::kAmber
                  : (ev.id == 2 || ev.id == 5 ? IM_COL32(75, 165, 255, 255)
                  : (ev.id == 3 || ev.id == 6 || ev.id == 8 ? theme::kGreen : theme::kOrange)));
        dl->AddRectFilled(p, pMax, hov ? GlassCol(245, 130, 31, 0.16f) : GlassCol(16, 20, 26, 0.26f));
        dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), hov ? theme::kOrange : acc);
        dl->AddRect(p, pMax, hov ? theme::kOrange : theme::kHairline, 0.0f, 0, 1.0f);

        char tBuf[64];
        std::snprintf(tBuf, sizeof(tBuf), "#%d  %s", ev.id, evName.c_str());
        dl->PushClipRect(ImVec2(p.x + ShdS(8.0f), p.y), ImVec2(pMax.x - ShdS(6.0f), pMax.y), true);
        dl->AddText(ImVec2(p.x + ShdS(10.0f), p.y + ShdS(7.0f)), hov ? theme::kAmber : (isChallenge ? theme::kRed : theme::kTextMain), tBuf);
        dl->AddText(ImVec2(p.x + ShdS(10.0f), p.y + ShdS(29.0f)), theme::kTextMuted, evDesc.c_str());
        dl->PopClipRect();

        if (clicked) {
            char cmd[32];
            std::snprintf(cmd, sizeof(cmd), "!event trigger %d", ev.id);
            FireSayAdmin(state, nowSec, sendCmd, cmd);
        }
        ImGui::PopID();
    }

    ImGui::Dummy(ImVec2(aw, ShdS(10.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    // Changelevel Delay (!cd) admin controls
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("CHANGELEVEL DELAY / 换图延迟保护 (!cd) 控制：", "CHANGELEVEL DELAY (!cd):"));
    const float cdW = std::floor((aw - gap * 5.0f) / 6.0f);
    if (ImGui::Button(UiTr("查看状态 (!cd)", "Status (!cd)"), ImVec2(cdW, ShdS(30.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!cd status");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("延长 +30s", "Extend +30s"), ImVec2(cdW, ShdS(30.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!cd add 30");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("取消倒计时", "Cancel Timer"), ImVec2(cdW, ShdS(30.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!cd cancel");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("开启保护", "Delay ON"), ImVec2(cdW, ShdS(30.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!cd on");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("关闭保护", "Delay OFF"), ImVec2(cdW, ShdS(30.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!cd off");
    ImGui::SameLine(0.0f, gap);
    const bool cfCdNow = (nowSec < g_cdNowConfirmUntil);
    ImGui::PushStyleColor(ImGuiCol_Button, cfCdNow ? theme::kRed : GlassCol(255, 90, 82, 0.28f));
    if (cfCdNow) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(cfCdNow ? UiTr("再次确认: 立即换图!", "Confirm: Switch Now!") : UiTr("立即换图 (!cd now)", "Switch Now (!cd now)"), ImVec2(cdW, ShdS(30.0f)))) {
        if (cfCdNow) { g_cdNowConfirmUntil = 0.0; FireSayAdmin(state, nowSec, sendCmd, "!cd now"); }
        else { g_cdNowConfirmUntil = nowSec + 5.0; }
    }
    if (cfCdNow) ImGui::PopStyleColor();
    ImGui::PopStyleColor();

    ImGui::Dummy(ImVec2(aw, ShdS(4.0f)));
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "%s", UiTr("默认延迟预设:", "Delay Presets:"));
    const int cdPresets[5] = { 30, 50, 75, 90, 120 };
    const char* cdPresetLbls[5] = { "30s", UiTr("50s (默认)", "50s (Def)"), "75s", "90s", "120s" };
    for (int i = 0; i < 5; ++i) {
        ImGui::SameLine(0.0f, gap);
        ImGui::PushID(760 + i);
        if (ImGui::Button(cdPresetLbls[i], ImVec2(ShdS(96.0f), ShdS(28.0f)))) {
            char cmd[32];
            std::snprintf(cmd, sizeof(cmd), "!cd delay %d", cdPresets[i]);
            FireSayAdmin(state, nowSec, sendCmd, cmd);
        }
        ImGui::PopID();
    }

    ImGui::Dummy(ImVec2(aw, ShdS(10.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    // Two-step destructive actions
    if (!canCtrl) ImGui::BeginDisabled();
    const bool cf1 = (nowSec < g_clearConfirmUntil);
    ImGui::PushStyleColor(ImGuiCol_Button, cf1 ? theme::kRed : GlassCol(255, 90, 82, 0.28f));
    if (cf1) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(cf1 ? UiTr("再次确认: 一键清除 Farm 怪", "Confirm: Clear Farm Mobs") : UiTr("一键清除 Farm 怪", "Clear Farm Mobs"), ImVec2(ShdS(230.0f), ShdS(34.0f)))) {
        if (cf1) { g_clearConfirmUntil = 0.0; SendFarmAction(state, nowSec, sendCmd, 8, 0); }
        else { g_clearConfirmUntil = nowSec + 5.0; }
    }
    if (cf1) ImGui::PopStyleColor();
    ImGui::PopStyleColor();

    ImGui::SameLine(0.0f, ShdS(10.0f));
    const bool cf2 = (nowSec < g_sweepConfirmUntil);
    ImGui::PushStyleColor(ImGuiCol_Button, cf2 ? theme::kRed : GlassCol(255, 90, 82, 0.28f));
    if (cf2) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(cf2 ? UiTr("再次确认: 清全图敌怪并暂停!", "Confirm: Wipe Map & Pause!") : UiTr("清全图敌怪并暂停 (慎用)", "Wipe All & Pause (Danger)"), ImVec2(ShdS(250.0f), ShdS(34.0f)))) {
        if (cf2) { g_sweepConfirmUntil = 0.0; SendFarmAction(state, nowSec, sendCmd, 9, 0); }
        else { g_sweepConfirmUntil = nowSec + 5.0; }
    }
    if (cf2) ImGui::PopStyleColor();
    ImGui::PopStyleColor();
    if (!canCtrl) ImGui::EndDisabled();
    ImGui::EndChild();
}

void RenderFeaturesTab(const FarmCatalog& catalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    const bool canCtrl = state.connected && state.farm.valid && !state.pendingFarmLock;
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##farm_opts", ImVec2(innerW, bodyH), true);
    ImGui::PopStyleColor();

    const bool en = IsEnglishUi();
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s",
                       UiTr("全部 15 项暗黑怪潮玩法开关（实时生效，已生成怪保留原词条）：",
                            "All 15 LightFarm Feature Toggles (applies to new spawns):"));
    const float aw = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(8.0f);
    const int cols = 3;
    const float cw = std::floor((aw - gap * (cols - 1)) / cols);
    const float ch = ShdS(48.0f);
    if (!canCtrl) ImGui::BeginDisabled();
    for (int i = 0; i < 15 && i < static_cast<int>(catalog.features.size()); ++i) {
        if (i % cols != 0) ImGui::SameLine(0.0f, gap);
        const bool on = state.farm.valid && state.farm.IsOptOn(i);
        const std::string fn = TranslateIn4Text(catalog.features[i], en);
        char lbl[64];
        std::snprintf(lbl, sizeof(lbl), "%s  [%s]", fn.c_str(), on ? UiTr("开", "ON") : UiTr("关", "OFF"));
        if (on) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kGreen); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        ImGui::PushID(800 + i);
        if (ImGui::Button(lbl, ImVec2(cw, ch))) SendFarmAction(state, nowSec, sendCmd, 2, i);
        ImGui::PopID();
        if (on) ImGui::PopStyleColor(2);
    }
    if (!canCtrl) ImGui::EndDisabled();
    ImGui::EndChild();
}

void RenderDifficultyTab(const FarmCatalog& catalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    const bool canCtrl = state.connected && state.farm.valid && !state.pendingFarmLock;
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##farm_diff", ImVec2(innerW, bodyH), true);
    ImGui::PopStyleColor();

    const float aw = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(8.0f);
    if (!canCtrl) ImGui::BeginDisabled();

    const bool en = IsEnglishUi();
    const bool tunedOn = state.farm.valid && state.farm.tuned;
    if (tunedOn) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kGreen); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(tunedOn ? UiTr("动态难度调整: 新版生效", "Dynamic Scaling: NEW") : UiTr("动态难度调整: 旧版伤害", "Dynamic Scaling: LEGACY"), ImVec2(ShdS(230.0f), ShdS(34.0f)))) SendFarmAction(state, nowSec, sendCmd, 5, 0);
    if (tunedOn) ImGui::PopStyleColor(2);
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("恢复推荐设置并开启", "Reset Recommended"), ImVec2(ShdS(190.0f), ShdS(34.0f)))) SendFarmAction(state, nowSec, sendCmd, 6, 0);

    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));
    ImGui::TextColored(ImColor(theme::kAmber).Value, UiTr("全局伤害系数（当前: %d%%）：", "Global Difficulty Scale (Current: %d%%):"), state.farm.farmPct);
    const int pcts[5] = { 80, 90, 100, 110, 120 };
    const float pw = std::floor((aw - gap * 4.0f) / 5.0f);
    for (int i = 0; i < 5; ++i) {
        if (i > 0) ImGui::SameLine(0.0f, gap);
        const bool sel = state.farm.valid && state.farm.farmPct == pcts[i];
        char pLbl[16];
        std::snprintf(pLbl, sizeof(pLbl), "%d%%", pcts[i]);
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        if (ImGui::Button(pLbl, ImVec2(pw, ShdS(32.0f)))) SendFarmAction(state, nowSec, sendCmd, 4, pcts[i]);
        if (sel) ImGui::PopStyleColor(2);
    }

    ImGui::Dummy(ImVec2(aw, ShdS(10.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("细项难度开关（7 项）：", "Fine-Grained Tuning (7):"));
    const float cw = std::floor((aw - gap * 2.0f) / 3.0f);
    for (int i = 0; i < 7 && i < static_cast<int>(catalog.tuning.size()); ++i) {
        if (i % 3 != 0) ImGui::SameLine(0.0f, gap);
        const bool on = state.farm.valid && state.farm.IsTuneOn(i);
        const std::string tn = TranslateIn4Text(catalog.tuning[i], en);
        char lbl[64];
        std::snprintf(lbl, sizeof(lbl), "%s  [%s]", tn.c_str(), on ? UiTr("开", "ON") : UiTr("关", "OFF"));
        if (on) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        ImGui::PushID(850 + i);
        if (ImGui::Button(lbl, ImVec2(cw, ShdS(44.0f)))) SendFarmAction(state, nowSec, sendCmd, 3, i);
        ImGui::PopID();
        if (on) ImGui::PopStyleColor(2);
    }

    if (!canCtrl) ImGui::EndDisabled();
    ImGui::EndChild();
}

void RenderTraitsTab(const FarmCatalog& catalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    const bool en = IsEnglishUi();
    const bool canCtrl = state.connected && state.farm.valid && !state.pendingFarmLock;
    const float gap = ShdS(4.0f);
    const char* cNames[7] = {
        UiTr("全部(50)", "All(50)"), UiTr("基础1-14", "Base 1-14"), UiTr("战斗15-22", "Combat 15-22"),
        UiTr("克制23-30", "Counter 23-30"), UiTr("死亡31-36", "Death 31-36"), UiTr("神话37-45", "Mythic 37-45"), UiTr("娱乐46-50", "Fun 46-50")
    };
    for (int c = 0; c < 7; ++c) {
        if (c > 0) ImGui::SameLine(0.0f, gap);
        const bool sel = (g_traitCat == c);
        const float cw = std::max(ShdS(66.0f), ImGui::CalcTextSize(cNames[c]).x + ShdS(16.0f));
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        if (ImGui::Button(cNames[c], ImVec2(cw, ShdS(26.0f)))) g_traitCat = c;
        if (sel) ImGui::PopStyleColor(2);
    }
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + ShdS(8.0f), innerW - ShdS(200.0f)));
    ImGui::SetNextItemWidth(ShdS(200.0f));
    ImGui::InputTextWithHint("##tr_search", UiTr("搜索词条...", "Search traits..."), g_traitSearch, sizeof(g_traitSearch));

    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##farm_traits", ImVec2(innerW, std::max(ShdS(140.0f), bodyH - ShdS(36.0f))), true);
    ImGui::PopStyleColor();

    const float aw = ImGui::GetContentRegionAvail().x;
    const int cols = 5;
    const float tGap = ShdS(6.0f);
    const float tw = std::floor((aw - tGap * (cols - 1)) / cols);
    const float th = ShdS(34.0f);
    const bool funOn = state.farm.valid && state.farm.IsOptOn(14);
    int placed = 0;

    if (!canCtrl) ImGui::BeginDisabled();
    for (int id1 = 1; id1 <= 50 && id1 <= static_cast<int>(catalog.traits.size()); ++id1) {
        if (g_traitCat == 1 && id1 > 14) continue;
        if (g_traitCat == 2 && (id1 < 15 || id1 > 22)) continue;
        if (g_traitCat == 3 && (id1 < 23 || id1 > 30)) continue;
        if (g_traitCat == 4 && (id1 < 31 || id1 > 36)) continue;
        if (g_traitCat == 5 && (id1 < 37 || id1 > 45)) continue;
        if (g_traitCat == 6 && id1 < 46) continue;
        const std::string& rawNm = catalog.traits[id1 - 1];
        const std::string nm = TranslateIn4Text(rawNm, en);
        if (g_traitSearch[0] != '\0' && !ContainsCI(rawNm, g_traitSearch) && !ContainsCI(nm, g_traitSearch)) continue;

        if (placed % cols != 0) ImGui::SameLine(0.0f, tGap);
        const bool locked = (id1 >= 46 && !funOn);
        const bool on = !locked && state.farm.valid && state.farm.IsTraitOn(id1);
        char lbl[64];
        std::snprintf(lbl, sizeof(lbl), "%02d %s %s", id1, nm.c_str(), locked ? UiTr("[关娱乐]", "[FunOff]") : (on ? UiTr("[开]", "[ON]") : UiTr("[关]", "[OFF]")));
        if (locked) ImGui::BeginDisabled();
        if (on) { ImGui::PushStyleColor(ImGuiCol_Button, GlassCol(46, 204, 113, 0.80f)); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        ImGui::PushID(900 + id1);
        if (ImGui::Button(lbl, ImVec2(tw, th))) SendFarmAction(state, nowSec, sendCmd, 7, id1);
        ImGui::PopID();
        if (on) ImGui::PopStyleColor(2);
        if (locked) ImGui::EndDisabled();
        ++placed;
    }
    if (!canCtrl) ImGui::EndDisabled();
    ImGui::EndChild();
}

void SendPadmCmd(AppState& state, double nowSec, SendCmdFn sendCmd, const std::string& cmd, bool allowFast = false) {
    if (!sendCmd || !state.IsAdmin() || cmd.empty()) return;
    if (!allowFast && nowSec < g_padmCooldown) return;
    if (!allowFast) g_padmCooldown = nowSec + 0.16;
    sendCmd(cmd.c_str());
}

void SelectTargetSlot(AppState& state, double nowSec, SendCmdFn sendCmd, int slot) {
    if (slot < 0) slot = 0;
    if (slot > 32) slot = 32;
    g_wmTargetSlot = slot;
    g_wmGrpConfirmUntil = 0.0;
    g_wmAllConfirmUntil = 0.0;
    g_xpResetConfirmUntil = 0.0;
    g_awAllZeroConfirmUntil = 0.0;
    g_lastInspectedSlot = slot;
    g_dataSyncSlot = -1;
    g_wmSyncSlot = -1;
    g_inspectRetryAt = nowSec + 1.0;
    if (state.connected && state.IsAdmin()) {
        SendPadmCmd(state, nowSec, sendCmd, EncodePadmInspect(slot), true);
    }
}

void EnsureTargetInspected(AppState& state, double nowSec, SendCmdFn sendCmd, bool hasData) {
    if (!state.connected || !state.IsAdmin() || g_wmTargetSlot <= 0) return;
    if (g_lastInspectedSlot != g_wmTargetSlot || (!hasData && nowSec >= g_inspectRetryAt)) {
        g_lastInspectedSlot = g_wmTargetSlot;
        g_inspectRetryAt = nowSec + 1.0;
        SendPadmCmd(state, nowSec, sendCmd, EncodePadmInspect(g_wmTargetSlot), true);
    }
}

void RenderTargetPicker(AppState& state, double nowSec, SendCmdFn sendCmd, float aw, float gap, const char* titleText) {
    const bool canCtrl = state.connected && state.IsAdmin();
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", titleText);
    if (!canCtrl) ImGui::BeginDisabled();
    if (ImGui::Button(UiTr("刷新玩家列表", "Refresh List"), ImVec2(ShdS(126.0f), ShdS(28.0f)))) {
        if (sendCmd) {
            sendCmd(EncodeSyncCmd("farm").c_str());
            if (g_wmTargetSlot > 0) SendPadmCmd(state, nowSec, sendCmd, EncodePadmInspect(g_wmTargetSlot), true);
        }
    }
    ImGui::SameLine(0.0f, gap);
    if (g_wmTargetSlot > 0) {
        if (ImGui::Button(UiTr("重新读取数值", "Reload Stats"), ImVec2(ShdS(120.0f), ShdS(28.0f)))) {
            g_dataSyncSlot = -1;
            g_wmSyncSlot = -1;
            SendPadmCmd(state, nowSec, sendCmd, EncodePadmInspect(g_wmTargetSlot), true);
        }
        ImGui::SameLine(0.0f, gap);
    }
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "%s", UiTr("当前选中:", "Target:"));
    ImGui::SameLine(0.0f, ShdS(6.0f));
    std::string targetDesc = UiTr("全服在线 (all)", "All Online (all)");
    if (g_wmTargetSlot > 0) {
        std::string pName;
        for (const auto& pl : state.farm.onlinePlayers) {
            if (pl.slot == g_wmTargetSlot) { pName = pl.name; break; }
        }
        char tb[96];
        if (!pName.empty()) std::snprintf(tb, sizeof(tb), "#%d %s", g_wmTargetSlot, pName.c_str());
        else std::snprintf(tb, sizeof(tb), "#%d", g_wmTargetSlot);
        targetDesc = tb;
    }
    ImGui::TextColored(ImColor(theme::kOrange).Value, "%s", targetDesc.c_str());

    ImGui::Dummy(ImVec2(aw, ShdS(4.0f)));
    const bool allSel = (g_wmTargetSlot == 0);
    if (allSel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(UiTr("全服在线 (all)", "All Online (all)"), ImVec2(ShdS(130.0f), ShdS(28.0f)))) SelectTargetSlot(state, nowSec, sendCmd, 0);
    if (allSel) ImGui::PopStyleColor(2);

    int col = 1;
    for (const auto& pl : state.farm.onlinePlayers) {
        if (col % 4 != 0) ImGui::SameLine(0.0f, gap);
        const bool sel = (g_wmTargetSlot == pl.slot);
        char lbl[96];
        std::snprintf(lbl, sizeof(lbl), "#%d %s", pl.slot, pl.name.c_str());
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        ImGui::PushID(1100 + pl.slot);
        if (ImGui::Button(lbl, ImVec2(ShdS(170.0f), ShdS(28.0f)))) SelectTargetSlot(state, nowSec, sendCmd, pl.slot);
        ImGui::PopID();
        if (sel) ImGui::PopStyleColor(2);
        ++col;
    }
    if (state.farm.onlinePlayers.empty()) {
        ImGui::SameLine(0.0f, gap);
        ImGui::TextColored(ImColor(theme::kTextMuted).Value, "%s",
                           UiTr("（暂未收到在线列表，可点「刷新玩家列表」或手动输编号）",
                                "(No list yet; click Refresh List or enter a slot)"));
    }

    ImGui::Dummy(ImVec2(aw, ShdS(4.0f)));
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "%s", UiTr("手动指定玩家编号 (0=all, 1~32):", "Manual Slot (0=all, 1-32):"));
    ImGui::SameLine(0.0f, gap);
    ImGui::SetNextItemWidth(ShdS(110.0f));
    int manualSlot = g_wmTargetSlot;
    if (ImGui::InputInt("##wm_slot_input", &manualSlot)) {
        SelectTargetSlot(state, nowSec, sendCmd, manualSlot);
    }
    if (!canCtrl) ImGui::EndDisabled();
}

void FormatMoneyStr(int money, char* buf, size_t bufSz) {
    if (money < 0) money = 0;
    std::string raw = std::to_string(money);
    std::string fmt = "$";
    int n = static_cast<int>(raw.size());
    for (int i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) fmt.push_back(',');
        fmt.push_back(raw[i]);
    }
    std::snprintf(buf, bufSz, "%s", fmt.c_str());
}

void RenderPlayerDataTab(AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##farm_player_data", ImVec2(innerW, bodyH), true);
    ImGui::PopStyleColor();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float aw = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(8.0f);
    const float barW = std::max(3.0f, ShdS(3.0f));
    const bool canCtrl = state.connected && state.IsAdmin();

    RenderTargetPicker(state, nowSec, sendCmd, aw, gap, UiTr("TARGET PLAYER / 选择要实时编辑的在线玩家（与网页管理台一致）：", "TARGET PLAYER (live editor synced with web panel):"));

    const auto& tg = state.farm.target;
    const bool hasTargetData = (g_wmTargetSlot > 0 && tg.valid && tg.slot == g_wmTargetSlot);
    EnsureTargetInspected(state, nowSec, sendCmd, hasTargetData);
    if (hasTargetData && g_dataSyncSlot != g_wmTargetSlot) {
        g_dataSyncSlot = g_wmTargetSlot;
        g_editLevel = tg.level;
        g_editPrestige = tg.prestige;
        g_editCoins = tg.coins;
        g_editMoney = tg.money;
    }

    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    // Live KPI bar for selected player
    if (g_wmTargetSlot > 0) {
        const float statH = ShdS(56.0f);
        const float sw = (aw - gap * 4.0f) / 5.0f;
        char k0[40], k1[40], k2[40], k3[40], k4[40];
        if (hasTargetData) {
            std::snprintf(k0, sizeof(k0), "P%d", tg.prestige);
            std::snprintf(k1, sizeof(k1), "Lv.%d", tg.level);
            std::snprintf(k2, sizeof(k2), UiTr("%d 枚", "%d"), tg.coins);
            FormatMoneyStr(tg.money, k3, sizeof(k3));
            std::snprintf(k4, sizeof(k4), "%d / %d", 100 + tg.hpTier * 25, 100 + tg.apTier * 25);
        } else {
            const char* sync = UiTr("同步中...", "Syncing...");
            std::snprintf(k0, sizeof(k0), "%s", sync);
            std::snprintf(k1, sizeof(k1), "%s", sync);
            std::snprintf(k2, sizeof(k2), "%s", sync);
            std::snprintf(k3, sizeof(k3), "%s", sync);
            std::snprintf(k4, sizeof(k4), "%s", sync);
        }
        struct Kpi { const char* k; const char* v; };
        const Kpi kpis[5] = {
            { UiTr("当前转生", "Prestige"), k0 },
            { UiTr("当前等级", "Level"), k1 },
            { UiTr("可用转生币", "Coins"), k2 },
            { UiTr("当前金币", "Gold"), k3 },
            { UiTr("血量/护甲上限", "HP / AP Cap"), k4 },
        };
        for (int i = 0; i < 5; ++i) {
            if (i > 0) ImGui::SameLine(0.0f, gap);
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImVec2 pMax(p.x + sw, p.y + statH);
            dl->AddRectFilled(p, pMax, GlassCol(16, 20, 26, 0.28f));
            dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), theme::kOrange);
            dl->AddRect(p, pMax, theme::kHairline, 0.0f, 0, 1.0f);
            dl->AddText(ImVec2(p.x + ShdS(10.0f), p.y + ShdS(7.0f)), theme::kTextMuted, kpis[i].k);
            dl->AddText(ImVec2(p.x + ShdS(10.0f), p.y + ShdS(28.0f)), theme::kAmber, kpis[i].v);
            ImGui::Dummy(ImVec2(sw, statH));
        }
        ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));
    } else {
        ImGui::TextColored(ImColor(theme::kAmber).Value, "%s",
                           UiTr("当前选中「全服在线 (all)」：下方仅开放全服发红包与全员满血满甲恢复；如需编辑个人等级/转生/转生币/金币请先点击上方具体玩家。",
                                "Target is ALL: only server-wide red packet and full heal are available. Pick a player above to edit stats."));
        ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));
    }

    if (!canCtrl) ImGui::BeginDisabled();

    // Single-player XP / Prestige / Coins editor
    if (g_wmTargetSlot > 0) {
        ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("LEVEL & PRESTIGE / 等级与转生（实时生效并写盘）：", "LEVEL & PRESTIGE (saves immediately):"));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(UiTr("等级:", "Level:"));
        ImGui::SameLine(0.0f, ShdS(6.0f));
        ImGui::SetNextItemWidth(ShdS(130.0f));
        ImGui::InputInt("##pd_lv", &g_editLevel);
        if (g_editLevel < 1) g_editLevel = 1;
        if (g_editLevel > 99999999) g_editLevel = 99999999;

        ImGui::SameLine(0.0f, ShdS(14.0f));
        ImGui::TextUnformatted(UiTr("转生次数:", "Prestige:"));
        ImGui::SameLine(0.0f, ShdS(6.0f));
        ImGui::SetNextItemWidth(ShdS(130.0f));
        ImGui::InputInt("##pd_pres", &g_editPrestige);
        if (g_editPrestige < 0) g_editPrestige = 0;
        if (g_editPrestige > 999999) g_editPrestige = 999999;

        ImGui::SameLine(0.0f, ShdS(12.0f));
        ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange);
        ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
        if (ImGui::Button(UiTr("应用等级与转生", "Apply Lv & Pres"), ImVec2(ShdS(150.0f), ShdS(28.0f)))) {
            SendPadmCmd(state, nowSec, sendCmd, EncodePadmXpSet(g_wmTargetSlot, g_editLevel, g_editPrestige));
        }
        ImGui::PopStyleColor(2);

        ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(UiTr("发放经验:", "Grant XP:"));
        ImGui::SameLine(0.0f, ShdS(6.0f));
        ImGui::SetNextItemWidth(ShdS(140.0f));
        ImGui::InputInt("##pd_xpadd", &g_editXpAdd);
        if (g_editXpAdd < 1) g_editXpAdd = 1;
        if (g_editXpAdd > 99999999) g_editXpAdd = 99999999;
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button(UiTr("发放 XP", "Give XP"), ImVec2(ShdS(92.0f), ShdS(28.0f)))) {
            SendPadmCmd(state, nowSec, sendCmd, EncodePadmXpAdd(g_wmTargetSlot, g_editXpAdd));
        }
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button(UiTr("+1万", "+10K"), ImVec2(ShdS(70.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmXpAdd(g_wmTargetSlot, 10000));
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button(UiTr("+10万", "+100K"), ImVec2(ShdS(76.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmXpAdd(g_wmTargetSlot, 100000));
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button(UiTr("+100万", "+1M"), ImVec2(ShdS(82.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmXpAdd(g_wmTargetSlot, 1000000));

        ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));
        ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("PRESTIGE COINS / 转生币编辑：", "PRESTIGE COINS:"));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(UiTr("目标数量:", "Target Coins:"));
        ImGui::SameLine(0.0f, ShdS(6.0f));
        ImGui::SetNextItemWidth(ShdS(130.0f));
        ImGui::InputInt("##pd_coins", &g_editCoins);
        if (g_editCoins < 0) g_editCoins = 0;
        if (g_editCoins > 999999) g_editCoins = 999999;
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button(UiTr("设为目标值##coin", "Set Coins##coin"), ImVec2(ShdS(106.0f), ShdS(28.0f)))) {
            SendPadmCmd(state, nowSec, sendCmd, EncodePadmCoinSet(g_wmTargetSlot, g_editCoins));
        }
        ImGui::SameLine(0.0f, ShdS(12.0f));
        if (ImGui::Button(UiTr("-1 币", "-1"), ImVec2(ShdS(64.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmCoinAdd(g_wmTargetSlot, -1));
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button(UiTr("+1 币", "+1"), ImVec2(ShdS(64.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmCoinAdd(g_wmTargetSlot, 1));
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button(UiTr("+5 币", "+5"), ImVec2(ShdS(64.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmCoinAdd(g_wmTargetSlot, 5));
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button(UiTr("+10 币", "+10"), ImVec2(ShdS(70.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmCoinAdd(g_wmTargetSlot, 10));

        ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));
        ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("ECONOMY / 金币编辑：", "ECONOMY / GOLD:"));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(UiTr("目标金币:", "Target Gold:"));
        ImGui::SameLine(0.0f, ShdS(6.0f));
        ImGui::SetNextItemWidth(ShdS(145.0f));
        ImGui::InputInt("##pd_money", &g_editMoney);
        if (g_editMoney < 0) g_editMoney = 0;
        if (g_editMoney > 999999999) g_editMoney = 999999999;
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button(UiTr("设为目标值##money", "Set Gold##money"), ImVec2(ShdS(106.0f), ShdS(28.0f)))) {
            SendPadmCmd(state, nowSec, sendCmd, EncodePadmMoneySet(g_wmTargetSlot, g_editMoney));
        }
        ImGui::SameLine(0.0f, ShdS(12.0f));
        if (ImGui::Button("+$10,000", ImVec2(ShdS(92.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmMoneyAdd(g_wmTargetSlot, 10000));
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button("+$100,000", ImVec2(ShdS(98.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmMoneyAdd(g_wmTargetSlot, 100000));
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button("+$1,000,000", ImVec2(ShdS(110.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmMoneyAdd(g_wmTargetSlot, 1000000));
    } else {
        ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("RED PACKET / 全服发放金币红包：", "RED PACKET (ALL PLAYERS):"));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(UiTr("红包金额:", "Amount:"));
        ImGui::SameLine(0.0f, ShdS(6.0f));
        ImGui::SetNextItemWidth(ShdS(150.0f));
        ImGui::InputInt("##pd_redpkt", &g_editMoneyAdd);
        if (g_editMoneyAdd < 1) g_editMoneyAdd = 1;
        if (g_editMoneyAdd > 999999999) g_editMoneyAdd = 999999999;
        ImGui::SameLine(0.0f, gap);
        ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange);
        ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
        if (ImGui::Button(UiTr("全服发红包 (+$)", "Gift All (+$)"), ImVec2(ShdS(140.0f), ShdS(28.0f)))) {
            SendPadmCmd(state, nowSec, sendCmd, EncodePadmMoneyAdd(0, g_editMoneyAdd));
        }
        ImGui::PopStyleColor(2);
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button("+$50,000", ImVec2(ShdS(92.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmMoneyAdd(0, 50000));
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button("+$200,000", ImVec2(ShdS(98.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmMoneyAdd(0, 200000));
        ImGui::SameLine(0.0f, gap);
        if (ImGui::Button("+$1,000,000", ImVec2(ShdS(110.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmMoneyAdd(0, 1000000));
    }

    ImGui::Dummy(ImVec2(aw, ShdS(10.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    // Quick heal + destructive XP reset
    ImGui::PushStyleColor(ImGuiCol_Button, GlassCol(46, 204, 113, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(g_wmTargetSlot == 0 ? UiTr("全员满血满甲恢复", "Heal All Full HP/AP") : UiTr("恢复该玩家满血满甲", "Heal Target Full HP/AP"), ImVec2(ShdS(190.0f), ShdS(34.0f)))) {
        SendPadmCmd(state, nowSec, sendCmd, EncodePadmHeal(g_wmTargetSlot));
    }
    ImGui::PopStyleColor(2);

    if (g_wmTargetSlot > 0) {
        ImGui::SameLine(0.0f, ShdS(12.0f));
        const bool cfRst = (nowSec < g_xpResetConfirmUntil);
        ImGui::PushStyleColor(ImGuiCol_Button, cfRst ? theme::kRed : GlassCol(255, 90, 82, 0.30f));
        if (cfRst) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
        if (ImGui::Button(cfRst ? UiTr("再次确认: 重置全部 XP/转生/技能/币!", "Confirm: Reset XP/Pres/Skills!") : UiTr("重置玩家 XP/转生/技能/转生币", "Reset XP / Pres / Skills / Coins"), ImVec2(ShdS(270.0f), ShdS(34.0f)))) {
            if (cfRst) {
                g_xpResetConfirmUntil = 0.0;
                SendPadmCmd(state, nowSec, sendCmd, EncodePadmXpReset(g_wmTargetSlot));
            } else {
                g_xpResetConfirmUntil = nowSec + 5.0;
            }
        }
        if (cfRst) ImGui::PopStyleColor();
        ImGui::PopStyleColor();
    }

    if (!canCtrl) ImGui::EndDisabled();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "%s",
                       UiTr("说明：所有数值直接写入服务端已有管理队列并立即保存生效，顶部数值约 0.5 秒内自动同步回显；服务端二次校验管理员权限。",
                            "Note: Changes save immediately server-side and sync back in ~0.5s. Admin access is re-verified on the server."));
    ImGui::EndChild();
}

void RenderMasteryEditorTab(const WmCatalog& wmCatalog, const AwCatalog& awCatalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##farm_wm_reset", ImVec2(innerW, bodyH), true);
    ImGui::PopStyleColor();

    const float aw = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(8.0f);
    const bool canCtrl = state.connected && state.IsAdmin();

    const bool en = IsEnglishUi();
    RenderTargetPicker(state, nowSec, sendCmd, aw, gap,
                       UiTr("TARGET PLAYER / 选择要实时编辑武器专精与觉醒的在线玩家：",
                            "TARGET PLAYER (live mastery & awakening editor):"));

    const auto& tg = state.farm.target;
    const bool hasWm = (g_wmTargetSlot > 0 && tg.slot == g_wmTargetSlot && tg.hasWm);
    const bool hasAw = (g_wmTargetSlot > 0 && tg.slot == g_wmTargetSlot && tg.hasAw);
    EnsureTargetInspected(state, nowSec, sendCmd, hasWm && hasAw);
    if (hasWm && g_wmSyncSlot != g_wmTargetSlot) {
        g_wmSyncSlot = g_wmTargetSlot;
        if (g_wmSelectedGrp >= 0 && g_wmSelectedGrp < kWmSkillCount) {
            g_editWmLv = tg.wmLv[g_wmSelectedGrp];
        }
    }

    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    if (!canCtrl) ImGui::BeginDisabled();

    // 18 Weapon Mastery group selector with LIVE levels
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s",
                       UiTr("WEAPON MASTERY / 18 组武器专精手动编辑（点击选中组，实时显示当前等级）：",
                            "WEAPON MASTERY (18 groups, click to select, live levels):"));
    const int grpCount = static_cast<int>(wmCatalog.skills.size());
    if (g_wmSelectedGrp >= grpCount && grpCount > 0) g_wmSelectedGrp = 0;
    const int cols = 6;
    const float gw = std::floor((aw - gap * (cols - 1)) / cols);
    const float gh = ShdS(34.0f);
    for (int i = 0; i < grpCount; ++i) {
        if (i % cols != 0) ImGui::SameLine(0.0f, gap);
        const bool sel = (g_wmSelectedGrp == i);
        const std::string skn = TranslateIn4Text(wmCatalog.skills[i].name, en);
        char lbl[80];
        if (hasWm && i < kWmSkillCount) std::snprintf(lbl, sizeof(lbl), "%02d %s [Lv.%d]", i + 1, skn.c_str(), tg.wmLv[i]);
        else std::snprintf(lbl, sizeof(lbl), "%02d %s", i + 1, skn.c_str());
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        ImGui::PushID(1200 + i);
        if (ImGui::Button(lbl, ImVec2(gw, gh))) {
            g_wmSelectedGrp = i;
            g_wmGrpConfirmUntil = 0.0;
            if (hasWm && i < kWmSkillCount) g_editWmLv = tg.wmLv[i];
        }
        ImGui::PopID();
        if (sel) ImGui::PopStyleColor(2);
    }

    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(UiTr("目标等级:", "Target Lv:"));
    ImGui::SameLine(0.0f, ShdS(6.0f));
    ImGui::SetNextItemWidth(ShdS(200.0f));
    ImGui::SliderInt("##wm_lv_slider", &g_editWmLv, 0, 100);
    ImGui::SameLine(0.0f, gap);
    ImGui::SetNextItemWidth(ShdS(92.0f));
    ImGui::InputInt("##wm_lv_input", &g_editWmLv);
    if (g_editWmLv < 0) g_editWmLv = 0;
    if (g_editWmLv > 100) g_editWmLv = 100;

    const int lvPresets[5] = { 0, 25, 50, 75, 100 };
    for (int i = 0; i < 5; ++i) {
        ImGui::SameLine(0.0f, ShdS(5.0f));
        char plbl[16];
        std::snprintf(plbl, sizeof(plbl), "Lv.%d", lvPresets[i]);
        if (ImGui::Button(plbl, ImVec2(ShdS(58.0f), ShdS(28.0f)))) {
            g_editWmLv = lvPresets[i];
            g_wmGrpConfirmUntil = 0.0;
            g_wmAllConfirmUntil = 0.0;
        }
    }

    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));
    const std::string selGrpName = (g_wmSelectedGrp >= 0 && g_wmSelectedGrp < grpCount)
        ? TranslateIn4Text(wmCatalog.skills[g_wmSelectedGrp].name, en)
        : std::string(UiTr("未知", "Unknown"));

    const bool needConfirmGrp = (g_editWmLv == 0);
    const bool cfGrp = needConfirmGrp && (nowSec < g_wmGrpConfirmUntil);
    char grpBtn[128];
    if (cfGrp) std::snprintf(grpBtn, sizeof(grpBtn), UiTr("再次确认: 清零「%s」Lv.0", "Confirm: Zero '%s'"), selGrpName.c_str());
    else std::snprintf(grpBtn, sizeof(grpBtn), UiTr("应用「%s」为 Lv.%d", "Set '%s' to Lv.%d"), selGrpName.c_str(), g_editWmLv);
    ImGui::PushStyleColor(ImGuiCol_Button, cfGrp ? theme::kRed : (needConfirmGrp ? GlassCol(255, 90, 82, 0.28f) : theme::kOrange));
    if (cfGrp || !needConfirmGrp) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(grpBtn, ImVec2(ShdS(260.0f), ShdS(34.0f)))) {
        if (!needConfirmGrp || cfGrp) {
            g_wmGrpConfirmUntil = 0.0;
            SendPadmCmd(state, nowSec, sendCmd, EncodePadmWmSet(g_wmTargetSlot, g_wmSelectedGrp + 1, g_editWmLv));
        } else {
            g_wmGrpConfirmUntil = nowSec + 5.0;
        }
    }
    if (cfGrp || !needConfirmGrp) ImGui::PopStyleColor();
    ImGui::PopStyleColor();

    ImGui::SameLine(0.0f, ShdS(10.0f));
    const bool cfAll = needConfirmGrp && (nowSec < g_wmAllConfirmUntil);
    char allBtn[128];
    if (cfAll) std::snprintf(allBtn, sizeof(allBtn), "%s", UiTr("再次确认: 清空全部 18 组 Lv.0!", "Confirm: Zero ALL 18 Groups!"));
    else std::snprintf(allBtn, sizeof(allBtn), UiTr("应用全部 18 组为 Lv.%d%s", "Set ALL 18 Groups to Lv.%d%s"), g_editWmLv, needConfirmGrp ? UiTr(" (慎用)", " (Danger)") : "");
    ImGui::PushStyleColor(ImGuiCol_Button, cfAll ? theme::kRed : (needConfirmGrp ? GlassCol(255, 90, 82, 0.34f) : GlassCol(46, 204, 113, 0.85f)));
    if (cfAll || !needConfirmGrp) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(allBtn, ImVec2(ShdS(280.0f), ShdS(34.0f)))) {
        if (!needConfirmGrp || cfAll) {
            g_wmAllConfirmUntil = 0.0;
            SendPadmCmd(state, nowSec, sendCmd, EncodePadmWmSet(g_wmTargetSlot, 0, g_editWmLv));
        } else {
            g_wmAllConfirmUntil = nowSec + 5.0;
        }
    }
    if (cfAll || !needConfirmGrp) ImGui::PopStyleColor();
    ImGui::PopStyleColor();

    ImGui::Dummy(ImVec2(aw, ShdS(10.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    // 28 Weapon Awakening editor
    const int gunCount = static_cast<int>(awCatalog.guns.size());
    if (g_awSelectedGun >= gunCount && gunCount > 0) g_awSelectedGun = 0;
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s",
                       UiTr("WEAPON AWAKENING / 28 把武器觉醒阶段设置（0~5 觉，实时生效）：",
                            "WEAPON AWAKENING (28 weapons, AW0-5, live):"));
    if (gunCount > 0) {
        const int awCols = 7;
        const float awW = std::floor((aw - gap * (awCols - 1)) / awCols);
        const float awH = ShdS(28.0f);
        for (int j = 0; j < gunCount; ++j) {
            if (j % awCols != 0) ImGui::SameLine(0.0f, gap);
            const bool sel = (g_awSelectedGun == j);
            const std::string gnm = TranslateIn4Text(awCatalog.guns[j].name, en);
            char lbl[64];
            if (hasAw && j < kAwGunCount) std::snprintf(lbl, sizeof(lbl), UiTr("%s [%d觉]", "%s [AW%d]"), gnm.c_str(), tg.awRank[j]);
            else std::snprintf(lbl, sizeof(lbl), "%s", gnm.c_str());
            if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
            ImGui::PushID(1400 + j);
            if (ImGui::Button(lbl, ImVec2(awW, awH))) {
                g_awSelectedGun = j;
                g_awAllZeroConfirmUntil = 0.0;
            }
            ImGui::PopID();
            if (sel) ImGui::PopStyleColor(2);
        }

        const std::string selGunNm = TranslateIn4Text(awCatalog.guns[g_awSelectedGun].name, en);
        ImGui::Dummy(ImVec2(aw, ShdS(5.0f)));
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ImColor(theme::kTextMuted).Value, UiTr("选中「%s」设为:", "Set '%s' to:"), selGunNm.c_str());
        for (int r = 0; r <= 5; ++r) {
            ImGui::SameLine(0.0f, ShdS(5.0f));
            char rlbl[24];
            std::snprintf(rlbl, sizeof(rlbl), UiTr("%d觉", "AW%d"), r);
            ImGui::PushID(1500 + r);
            if (ImGui::Button(rlbl, ImVec2(ShdS(54.0f), ShdS(28.0f)))) {
                SendPadmCmd(state, nowSec, sendCmd, EncodePadmAwSet(g_wmTargetSlot, g_awSelectedGun, r));
            }
            ImGui::PopID();
        }
        ImGui::SameLine(0.0f, ShdS(14.0f));
        const bool cfAw0 = (nowSec < g_awAllZeroConfirmUntil);
        ImGui::PushStyleColor(ImGuiCol_Button, cfAw0 ? theme::kRed : GlassCol(255, 90, 82, 0.28f));
        if (cfAw0) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
        if (ImGui::Button(cfAw0 ? UiTr("再次确认: 全0觉", "Confirm: All AW0") : UiTr("全武器0觉", "All AW0"), ImVec2(ShdS(110.0f), ShdS(28.0f)))) {
            if (cfAw0) { g_awAllZeroConfirmUntil = 0.0; SendPadmCmd(state, nowSec, sendCmd, EncodePadmAwSet(g_wmTargetSlot, -1, 0)); }
            else { g_awAllZeroConfirmUntil = nowSec + 5.0; }
        }
        if (cfAw0) ImGui::PopStyleColor();
        ImGui::PopStyleColor();
        ImGui::SameLine(0.0f, ShdS(6.0f));
        if (ImGui::Button(UiTr("全武器1觉", "All AW1"), ImVec2(ShdS(88.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmAwSet(g_wmTargetSlot, -1, 1));
        ImGui::SameLine(0.0f, ShdS(6.0f));
        if (ImGui::Button(UiTr("全武器5觉", "All AW5"), ImVec2(ShdS(88.0f), ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmAwSet(g_wmTargetSlot, -1, 5));
    }

    ImGui::Dummy(ImVec2(aw, ShdS(10.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    // Ultimate & FX quick controls
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", UiTr("ULTIMATE & FX DEBUG / 大招与特效管理：", "ULTIMATE & FX DEBUG:"));
    const float uBtnW = std::floor((aw - gap * 7.0f) / 8.0f);
    if (ImGui::Button(UiTr("重置冷却", "Reset CD"), ImVec2(uBtnW, ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmUltOp(g_wmTargetSlot, 1));
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("临时满级开", "Temp Max ON"), ImVec2(uBtnW, ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmUltOp(g_wmTargetSlot, 2));
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("临时满级关", "Temp Max OFF"), ImVec2(uBtnW, ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmUltOp(g_wmTargetSlot, 3));
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("免CD开", "No-CD ON"), ImVec2(uBtnW, ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmUltOp(g_wmTargetSlot, 4));
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("免CD关", "No-CD OFF"), ImVec2(uBtnW, ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmUltOp(g_wmTargetSlot, 5));
    ImGui::SameLine(0.0f, gap);
    const bool cfStop = (nowSec < g_ultStopConfirmUntil);
    ImGui::PushStyleColor(ImGuiCol_Button, cfStop ? theme::kRed : GlassCol(255, 90, 82, 0.28f));
    if (cfStop) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(cfStop ? UiTr("确认停大招", "Confirm Stop") : UiTr("全服停大招", "Stop All Ults"), ImVec2(uBtnW, ShdS(28.0f)))) {
        if (cfStop) { g_ultStopConfirmUntil = 0.0; SendPadmCmd(state, nowSec, sendCmd, EncodePadmUltOp(0, 6)); }
        else { g_ultStopConfirmUntil = nowSec + 5.0; }
    }
    if (cfStop) ImGui::PopStyleColor();
    ImGui::PopStyleColor();
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("暂停特效", "Pause FX"), ImVec2(uBtnW, ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmUltOp(0, 7));
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button(UiTr("恢复特效", "Resume FX"), ImVec2(uBtnW, ShdS(28.0f)))) SendPadmCmd(state, nowSec, sendCmd, EncodePadmUltOp(0, 8));

    if (!canCtrl) ImGui::EndDisabled();

    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "%s",
                       UiTr("说明：设为 Lv.0 会同步清零对应武器觉醒点并写盘；设为 100 时觉醒点保底 500；所有操作经服务端二次校验并立即生效。",
                            "Note: Lv.0 also clears awakening pts; Lv.100 ensures >= 500 pts. All actions are verified server-side."));
    ImGui::EndChild();
}

} // namespace

void ResetFarmUiSession() {
    g_lastInspectedSlot = -1;
    g_dataSyncSlot = -1;
    g_wmSyncSlot = -1;
    g_inspectRetryAt = 0.0;
}

bool RenderFarmPanel(const FarmCatalog& catalog,
                     const WmCatalog& wmCatalog,
                     const AwCatalog& awCatalog,
                     AppState& state,
                     double nowSec,
                     SendCmdFn sendCmd,
                     bool* requestClose,
                     unsigned int blurTexId) {
    if (state.pendingFarmLock && nowSec >= state.pendingFarmLockUntil) state.pendingFarmLock = false;

    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    if (!BeginShdGlassWindow("##in4_farm_admin", blurTexId, wx, wy, ww, wh)) {
        ImGui::End();
        return false;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    const bool isAdmin = state.IsAdmin();
    bool backClicked = DrawShdPanelHeader(dl, innerLeft, innerRight, ImGui::GetCursorScreenPos().y,
                                          "SHD // ADMIN CONSOLE & LIGHTFARM", UiTr("管理员控制台 (!farm / !event)", "Admin Console (!farm / !event)"),
                                          true,
                                          isAdmin ? UiTr("已鉴权 ADMIN", "ADMIN VERIFIED") : UiTr("仅管理员可用", "ADMIN ONLY"),
                                          isAdmin ? GlassCol(255, 90, 82, 0.85f) : GlassCol(24, 30, 38, 0.72f),
                                          isAdmin ? theme::kRed : theme::kHairline,
                                          isAdmin ? theme::kTextDark : theme::kTextMuted,
                                          UiTr("服务端二次鉴权保护", "Server-Side Auth"), theme::kTextMuted,
                                          requestClose);

    if (!isAdmin) {
        ImGui::TextColored(ImColor(theme::kRed).Value, "%s",
                           UiTr("当前账号未通过服务端管理员鉴权（AdminLevel < ADMIN_YES），所有操作已锁定。",
                                "Admin verification failed (AdminLevel < ADMIN_YES). All controls locked."));
        DrawShdPanelFooter(dl, innerLeft, innerRight, 0.0f, state, nowSec,
                           UiTr("[O]/[ESC] 关闭  |  仅管理员可操作", "[O]/[ESC] Close  |  Admin only"));
        ImGui::End();
        return backClicked;
    }

    // 6 Underline Tabs
    const float tabY = ImGui::GetCursorScreenPos().y;
    const float tabH = ShdS(30.0f);
    float tabX = innerLeft;
    const char* tabNames[6] = {
        UiTr("总览与事件", "Overview & Events"),
        UiTr("玩法开关 (15项)", "Features (15)"),
        UiTr("难度调整", "Difficulty"),
        UiTr("50 词条开关", "50 Traits"),
        UiTr("玩家数据管理", "Player Data"),
        UiTr("专精与觉醒管理", "Mastery & AW")
    };
    for (int t = 0; t < 6; ++t) {
        const bool active = (g_farmTab == t);
        ImVec2 ts = ImGui::CalcTextSize(tabNames[t]);
        const float tw = ts.x + ShdS(22.0f);
        ImGui::SetCursorScreenPos(ImVec2(tabX, tabY));
        ImGui::PushID(980 + t);
        bool clicked = ImGui::InvisibleButton("##ftab", ImVec2(tw, tabH));
        bool hov = ImGui::IsItemHovered();
        ImGui::PopID();
        if (active) {
            dl->AddRectFilled(ImVec2(tabX, tabY), ImVec2(tabX + tw, tabY + tabH), GlassCol(245, 130, 31, 0.14f));
            dl->AddLine(ImVec2(tabX, tabY + tabH - 1.0f), ImVec2(tabX + tw, tabY + tabH - 1.0f), theme::kOrange, std::max(2.0f, ShdS(2.0f)));
        } else if (hov) {
            dl->AddRectFilled(ImVec2(tabX, tabY), ImVec2(tabX + tw, tabY + tabH), GlassCol(255, 255, 255, 0.06f));
        }
        dl->AddText(ImVec2(tabX + ShdS(11.0f), std::floor(tabY + (tabH - ts.y) * 0.5f)),
                    active ? theme::kOrange : (hov ? theme::kTextMain : theme::kTextMuted), tabNames[t]);
        if (clicked) g_farmTab = t;
        tabX += tw + ShdS(4.0f);
    }
    dl->AddLine(ImVec2(innerLeft, tabY + tabH), ImVec2(innerRight, tabY + tabH), theme::kHairline, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerLeft, tabY + tabH + ShdS(10.0f)));

    const float footerH = ShdS(38.0f);
    const float bodyH = std::max(ShdS(180.0f), ImGui::GetContentRegionAvail().y - footerH);

    if (g_farmTab == 0) RenderOverviewTab(catalog, state, nowSec, sendCmd, innerW, bodyH);
    else if (g_farmTab == 1) RenderFeaturesTab(catalog, state, nowSec, sendCmd, innerW, bodyH);
    else if (g_farmTab == 2) RenderDifficultyTab(catalog, state, nowSec, sendCmd, innerW, bodyH);
    else if (g_farmTab == 3) RenderTraitsTab(catalog, state, nowSec, sendCmd, innerW, bodyH);
    else if (g_farmTab == 4) RenderPlayerDataTab(state, nowSec, sendCmd, innerW, bodyH);
    else RenderMasteryEditorTab(wmCatalog, awCatalog, state, nowSec, sendCmd, innerW, bodyH);

    DrawShdPanelFooter(dl, innerLeft, innerRight, 0.0f, state, nowSec,
                       UiTr("[O]/[ESC] 关闭  |  破坏性清场带 5 秒二次确认  |  全部操作经服务端校验",
                            "[O]/[ESC] Close  |  5s confirm on wipe actions  |  All actions verified server-side"));
    ImGui::End();
    return backClicked;
}

} // namespace in4
