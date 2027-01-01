#include "ui_farm.h"
#include "in4_net.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>

namespace in4 {

namespace {

int    g_farmTab = 0;       // 0=overview/events, 1=15 opts, 2=difficulty, 3=50 traits, 4=wm reset
int    g_traitCat = 0;      // 0=all, 1=1..14, 2=15..22, 3=23..30, 4=31..36, 5=37..45, 6=46..50
char   g_traitSearch[64] = "";
double g_farmSayCooldown = 0.0;
double g_clearConfirmUntil = 0.0;
double g_sweepConfirmUntil = 0.0;
double g_cdNowConfirmUntil = 0.0;
int    g_wmTargetSlot = 0;  // 0 = all online players, 1..32 = specific player slot
int    g_wmSelectedGrp = 0; // 0..17 weapon mastery group index
double g_wmGrpConfirmUntil = 0.0;
double g_wmAllConfirmUntil = 0.0;

bool ContainsCI(const std::string& hay, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    std::string h = hay, q = needle;
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return h.find(q) != std::string::npos;
}

const char* ModeLabel(const FarmSnapshot& fm) noexcept {
    if (!fm.ready) return "本图禁用";
    if (fm.mode == 0) return "已暂停";
    if (fm.mode == 1) return "低负载";
    if (fm.mode == 2) return "标准";
    return "狂潮";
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
    state.toast.text = std::string("已执行: ") + sayText;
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

    // Mode Selector Row
    ImGui::TextColored(ImColor(theme::kAmber).Value, "LIGHTFARM MODE / 暗黑怪潮模式（实时状态: %s）", fm.valid ? ModeLabel(fm) : "等待同步");
    const char* mNames[4] = { "暂停 / 关闭", "低负载", "标准模式", "狂潮模式" };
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
    std::snprintf(s0, sizeof(s0), "%d / %d (跟%d)", fm.live, fm.cap, fm.tracked);
    std::snprintf(s1, sizeof(s1), "%d / %d", fm.entCur, fm.entMax);
    std::snprintf(s2, sizeof(s2), "%d/300 (待%d)", fm.world, fm.bosses);
    std::snprintf(s3, sizeof(s3), "%d | %s", fm.chaos, fm.blood ? "血月!" : "常规");
    std::snprintf(s4, sizeof(s4), "%dms | 补%d 检%d", fm.peakMs, fm.perSpawn, fm.perUpdate);
    struct Kpi { const char* k; const char* v; };
    const Kpi kpis[5] = {
        { "活怪 / 上限", s0 },
        { "实体占用", s1 },
        { "世界BOSS进度", s2 },
        { "混沌 / 血月", s3 },
        { "峰值帧 / 负载", s4 },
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
    ImGui::TextColored(ImColor(theme::kAmber).Value, "DIRECTOR EVENTS / 导演事件控制（点击立即在全图触发，8 项增益 + 4 项挑战）：");
    if (ImGui::Button("开启自动事件 (5~7m)", ImVec2(ShdS(180.0f), ShdS(28.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!event on");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("暂停自动事件", ImVec2(ShdS(136.0f), ShdS(28.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!event off");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("存活精英列表", ImVec2(ShdS(136.0f), ShdS(28.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!farm elites");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("词条说明广播", ImVec2(ShdS(136.0f), ShdS(28.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!farm traits");

    ImGui::Dummy(ImVec2(aw, ShdS(4.0f)));
    const int evCols = 3;
    const float evW = std::floor((aw - gap * (evCols - 1)) / static_cast<float>(evCols));
    const float evH = ShdS(54.0f);
    for (size_t i = 0; i < catalog.events.size(); ++i) {
        const FarmEventDef& ev = catalog.events[i];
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
        std::snprintf(tBuf, sizeof(tBuf), "#%d  %s", ev.id, ev.name.c_str());
        dl->PushClipRect(ImVec2(p.x + ShdS(8.0f), p.y), ImVec2(pMax.x - ShdS(6.0f), pMax.y), true);
        dl->AddText(ImVec2(p.x + ShdS(10.0f), p.y + ShdS(7.0f)), hov ? theme::kAmber : (isChallenge ? theme::kRed : theme::kTextMain), tBuf);
        dl->AddText(ImVec2(p.x + ShdS(10.0f), p.y + ShdS(29.0f)), theme::kTextMuted, ev.desc.c_str());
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
    ImGui::TextColored(ImColor(theme::kAmber).Value, "CHANGELEVEL DELAY / 换图延迟保护 (!cd) 控制：");
    const float cdW = std::floor((aw - gap * 5.0f) / 6.0f);
    if (ImGui::Button("查看状态 (!cd)", ImVec2(cdW, ShdS(30.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!cd status");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("延长 +30s", ImVec2(cdW, ShdS(30.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!cd add 30");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("取消倒计时", ImVec2(cdW, ShdS(30.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!cd cancel");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("开启保护", ImVec2(cdW, ShdS(30.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!cd on");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("关闭保护", ImVec2(cdW, ShdS(30.0f)))) FireSayAdmin(state, nowSec, sendCmd, "!cd off");
    ImGui::SameLine(0.0f, gap);
    const bool cfCdNow = (nowSec < g_cdNowConfirmUntil);
    ImGui::PushStyleColor(ImGuiCol_Button, cfCdNow ? theme::kRed : GlassCol(255, 90, 82, 0.28f));
    if (cfCdNow) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(cfCdNow ? "再次确认: 立即换图!" : "立即换图 (!cd now)", ImVec2(cdW, ShdS(30.0f)))) {
        if (cfCdNow) { g_cdNowConfirmUntil = 0.0; FireSayAdmin(state, nowSec, sendCmd, "!cd now"); }
        else { g_cdNowConfirmUntil = nowSec + 5.0; }
    }
    if (cfCdNow) ImGui::PopStyleColor();
    ImGui::PopStyleColor();

    ImGui::Dummy(ImVec2(aw, ShdS(4.0f)));
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "默认延迟预设:");
    const int cdPresets[5] = { 30, 50, 75, 90, 120 };
    const char* cdPresetLbls[5] = { "30s", "50s (默认)", "75s", "90s", "120s" };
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
    if (ImGui::Button(cf1 ? "再次确认: 一键清除 Farm 怪" : "一键清除 Farm 怪", ImVec2(ShdS(230.0f), ShdS(34.0f)))) {
        if (cf1) { g_clearConfirmUntil = 0.0; SendFarmAction(state, nowSec, sendCmd, 8, 0); }
        else { g_clearConfirmUntil = nowSec + 5.0; }
    }
    if (cf1) ImGui::PopStyleColor();
    ImGui::PopStyleColor();

    ImGui::SameLine(0.0f, ShdS(10.0f));
    const bool cf2 = (nowSec < g_sweepConfirmUntil);
    ImGui::PushStyleColor(ImGuiCol_Button, cf2 ? theme::kRed : GlassCol(255, 90, 82, 0.28f));
    if (cf2) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(cf2 ? "再次确认: 清全图敌怪并暂停!" : "清全图敌怪并暂停 (慎用)", ImVec2(ShdS(250.0f), ShdS(34.0f)))) {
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

    ImGui::TextColored(ImColor(theme::kAmber).Value, "全部 15 项暗黑怪潮玩法开关（实时生效，已生成怪保留原词条）：");
    const float aw = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(8.0f);
    const int cols = 3;
    const float cw = std::floor((aw - gap * (cols - 1)) / cols);
    const float ch = ShdS(48.0f);
    if (!canCtrl) ImGui::BeginDisabled();
    for (int i = 0; i < 15 && i < static_cast<int>(catalog.features.size()); ++i) {
        if (i % cols != 0) ImGui::SameLine(0.0f, gap);
        const bool on = state.farm.valid && state.farm.IsOptOn(i);
        char lbl[64];
        std::snprintf(lbl, sizeof(lbl), "%s  [%s]", catalog.features[i].c_str(), on ? "开" : "关");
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

    const bool tunedOn = state.farm.valid && state.farm.tuned;
    if (tunedOn) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kGreen); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
    if (ImGui::Button(tunedOn ? "动态难度调整: 新版生效" : "动态难度调整: 旧版伤害", ImVec2(ShdS(230.0f), ShdS(34.0f)))) SendFarmAction(state, nowSec, sendCmd, 5, 0);
    if (tunedOn) ImGui::PopStyleColor(2);
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("恢复推荐设置并开启", ImVec2(ShdS(190.0f), ShdS(34.0f)))) SendFarmAction(state, nowSec, sendCmd, 6, 0);

    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));
    ImGui::TextColored(ImColor(theme::kAmber).Value, "全局伤害系数（当前: %d%%）：", state.farm.farmPct);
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
    ImGui::TextColored(ImColor(theme::kAmber).Value, "细项难度开关（7 项）：");
    const float cw = std::floor((aw - gap * 2.0f) / 3.0f);
    for (int i = 0; i < 7 && i < static_cast<int>(catalog.tuning.size()); ++i) {
        if (i % 3 != 0) ImGui::SameLine(0.0f, gap);
        const bool on = state.farm.valid && state.farm.IsTuneOn(i);
        char lbl[64];
        std::snprintf(lbl, sizeof(lbl), "%s  [%s]", catalog.tuning[i].c_str(), on ? "开" : "关");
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
    const bool canCtrl = state.connected && state.farm.valid && !state.pendingFarmLock;
    const float gap = ShdS(4.0f);
    const char* cNames[7] = { "全部(50)", "基础1-14", "战斗15-22", "克制23-30", "死亡31-36", "神话37-45", "娱乐46-50" };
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
    ImGui::InputTextWithHint("##tr_search", "搜索词条...", g_traitSearch, sizeof(g_traitSearch));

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
        const std::string& nm = catalog.traits[id1 - 1];
        if (g_traitSearch[0] != '\0' && !ContainsCI(nm, g_traitSearch)) continue;

        if (placed % cols != 0) ImGui::SameLine(0.0f, tGap);
        const bool locked = (id1 >= 46 && !funOn);
        const bool on = !locked && state.farm.valid && state.farm.IsTraitOn(id1);
        char lbl[64];
        std::snprintf(lbl, sizeof(lbl), "%02d %s %s", id1, nm.c_str(), locked ? "[关娱乐]" : (on ? "[开]" : "[关]"));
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

void RenderMasteryResetTab(const WmCatalog& wmCatalog, AppState& state, double nowSec, SendCmdFn sendCmd, float innerW, float bodyH) {
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##farm_wm_reset", ImVec2(innerW, bodyH), true);
    ImGui::PopStyleColor();

    const float aw = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(8.0f);
    const bool canCtrl = state.connected && state.IsAdmin();

    // Online player target row
    ImGui::TextColored(ImColor(theme::kAmber).Value, "TARGET PLAYER / 选择要清除武器专精的在线玩家：");
    if (!canCtrl) ImGui::BeginDisabled();
    if (ImGui::Button("刷新玩家列表", ImVec2(ShdS(126.0f), ShdS(28.0f)))) {
        if (sendCmd) sendCmd(EncodeSyncCmd("farm").c_str());
    }
    ImGui::SameLine(0.0f, gap);
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "当前选中:");
    ImGui::SameLine(0.0f, ShdS(6.0f));
    std::string targetDesc = "全服在线 (all)";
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
    if (ImGui::Button("全服在线 (all)", ImVec2(ShdS(130.0f), ShdS(28.0f)))) { g_wmTargetSlot = 0; g_wmGrpConfirmUntil = 0.0; g_wmAllConfirmUntil = 0.0; }
    if (allSel) ImGui::PopStyleColor(2);

    int col = 1;
    for (const auto& pl : state.farm.onlinePlayers) {
        if (col % 4 != 0) ImGui::SameLine(0.0f, gap);
        const bool sel = (g_wmTargetSlot == pl.slot);
        char lbl[96];
        std::snprintf(lbl, sizeof(lbl), "#%d %s", pl.slot, pl.name.c_str());
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        ImGui::PushID(1100 + pl.slot);
        if (ImGui::Button(lbl, ImVec2(ShdS(170.0f), ShdS(28.0f)))) {
            g_wmTargetSlot = pl.slot;
            g_wmGrpConfirmUntil = 0.0;
            g_wmAllConfirmUntil = 0.0;
        }
        ImGui::PopID();
        if (sel) ImGui::PopStyleColor(2);
        ++col;
    }
    if (state.farm.onlinePlayers.empty()) {
        ImGui::SameLine(0.0f, gap);
        ImGui::TextColored(ImColor(theme::kTextMuted).Value, "（暂未收到在线列表，可点「刷新玩家列表」或手动输编号）");
    }

    ImGui::Dummy(ImVec2(aw, ShdS(4.0f)));
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "手动指定玩家编号 (0=all, 1~32):");
    ImGui::SameLine(0.0f, gap);
    ImGui::SetNextItemWidth(ShdS(100.0f));
    int manualSlot = g_wmTargetSlot;
    if (ImGui::InputInt("##wm_slot_input", &manualSlot)) {
        if (manualSlot < 0) manualSlot = 0;
        if (manualSlot > 32) manualSlot = 32;
        g_wmTargetSlot = manualSlot;
    }

    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));

    // 18 Weapon Mastery group selector
    ImGui::TextColored(ImColor(theme::kAmber).Value, "WEAPON MASTERY GROUP / 选择要清零的专精组（18 组）：");
    const int grpCount = static_cast<int>(wmCatalog.skills.size());
    if (g_wmSelectedGrp >= grpCount && grpCount > 0) g_wmSelectedGrp = 0;
    const int cols = 6;
    const float gw = std::floor((aw - gap * (cols - 1)) / cols);
    const float gh = ShdS(34.0f);
    for (int i = 0; i < grpCount; ++i) {
        if (i % cols != 0) ImGui::SameLine(0.0f, gap);
        const bool sel = (g_wmSelectedGrp == i);
        char lbl[64];
        std::snprintf(lbl, sizeof(lbl), "%02d %s", i + 1, wmCatalog.skills[i].name.c_str());
        if (sel) { ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange); ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark); }
        ImGui::PushID(1200 + i);
        if (ImGui::Button(lbl, ImVec2(gw, gh))) {
            g_wmSelectedGrp = i;
            g_wmGrpConfirmUntil = 0.0;
        }
        ImGui::PopID();
        if (sel) ImGui::PopStyleColor(2);
    }

    ImGui::Dummy(ImVec2(aw, ShdS(10.0f)));
    const char* selGrpName = (g_wmSelectedGrp >= 0 && g_wmSelectedGrp < grpCount)
        ? wmCatalog.skills[g_wmSelectedGrp].name.c_str()
        : "未知";

    // Two-step destructive buttons (5s confirm)
    const bool cfGrp = (nowSec < g_wmGrpConfirmUntil);
    char grpBtn[128];
    if (cfGrp) std::snprintf(grpBtn, sizeof(grpBtn), "再次确认: 清零「%s」Lv.0", selGrpName);
    else std::snprintf(grpBtn, sizeof(grpBtn), "清除选中专精「%s」Lv.0", selGrpName);
    ImGui::PushStyleColor(ImGuiCol_Button, cfGrp ? theme::kRed : GlassCol(255, 90, 82, 0.28f));
    if (cfGrp) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(grpBtn, ImVec2(ShdS(270.0f), ShdS(36.0f)))) {
        if (cfGrp) {
            g_wmGrpConfirmUntil = 0.0;
            char cmd[64];
            if (g_wmTargetSlot == 0) std::snprintf(cmd, sizeof(cmd), "!wm set 0 all %d", g_wmSelectedGrp + 1);
            else std::snprintf(cmd, sizeof(cmd), "!wm set 0 #%d %d", g_wmTargetSlot, g_wmSelectedGrp + 1);
            FireSayAdmin(state, nowSec, sendCmd, cmd);
        } else {
            g_wmGrpConfirmUntil = nowSec + 5.0;
        }
    }
    if (cfGrp) ImGui::PopStyleColor();
    ImGui::PopStyleColor();

    ImGui::SameLine(0.0f, ShdS(10.0f));
    const bool cfAll = (nowSec < g_wmAllConfirmUntil);
    ImGui::PushStyleColor(ImGuiCol_Button, cfAll ? theme::kRed : GlassCol(255, 90, 82, 0.34f));
    if (cfAll) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
    if (ImGui::Button(cfAll ? "再次确认: 清空该目标全部专精 Lv.0!" : "清空该目标全部专精 Lv.0 (慎用)", ImVec2(ShdS(280.0f), ShdS(36.0f)))) {
        if (cfAll) {
            g_wmAllConfirmUntil = 0.0;
            char cmd[64];
            if (g_wmTargetSlot == 0) std::snprintf(cmd, sizeof(cmd), "!wm set 0 all");
            else std::snprintf(cmd, sizeof(cmd), "!wm set 0 #%d", g_wmTargetSlot);
            FireSayAdmin(state, nowSec, sendCmd, cmd);
        } else {
            g_wmAllConfirmUntil = nowSec + 5.0;
        }
    }
    if (cfAll) ImGui::PopStyleColor();
    ImGui::PopStyleColor();
    if (!canCtrl) ImGui::EndDisabled();

    ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));
    ImGui::TextColored(ImColor(theme::kTextMuted).Value, "说明：清除专精会同步清零对应武器觉醒点并立即写盘，仅作用于当前在线玩家；服务端会再次校验管理员权限。");
    ImGui::EndChild();
}

} // namespace

bool RenderFarmPanel(const FarmCatalog& catalog,
                     const WmCatalog& wmCatalog,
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
                                          "SHD // ADMIN CONSOLE & LIGHTFARM", "管理员控制台 (!farm / !event)",
                                          true,
                                          isAdmin ? "已鉴权 ADMIN" : "仅管理员可用",
                                          isAdmin ? GlassCol(255, 90, 82, 0.85f) : GlassCol(24, 30, 38, 0.72f),
                                          isAdmin ? theme::kRed : theme::kHairline,
                                          isAdmin ? theme::kTextDark : theme::kTextMuted,
                                          "服务端二次鉴权保护", theme::kTextMuted,
                                          requestClose);

    if (!isAdmin) {
        ImGui::TextColored(ImColor(theme::kRed).Value, "当前账号未通过服务端管理员鉴权（AdminLevel < ADMIN_YES），所有操作已锁定。");
        DrawShdPanelFooter(dl, innerLeft, innerRight, 0.0f, state, nowSec, "[O]/[ESC] 关闭  |  仅管理员可操作");
        ImGui::End();
        return backClicked;
    }

    // 5 Underline Tabs
    const float tabY = ImGui::GetCursorScreenPos().y;
    const float tabH = ShdS(30.0f);
    float tabX = innerLeft;
    const char* tabNames[5] = { "总览与事件", "玩法开关 (15项)", "难度调整", "50 词条开关", "专精管理" };
    for (int t = 0; t < 5; ++t) {
        const bool active = (g_farmTab == t);
        ImVec2 ts = ImGui::CalcTextSize(tabNames[t]);
        const float tw = ts.x + ShdS(26.0f);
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
        dl->AddText(ImVec2(tabX + ShdS(13.0f), std::floor(tabY + (tabH - ts.y) * 0.5f)),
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
    else RenderMasteryResetTab(wmCatalog, state, nowSec, sendCmd, innerW, bodyH);

    DrawShdPanelFooter(dl, innerLeft, innerRight, 0.0f, state, nowSec,
                       "[O]/[ESC] 关闭  |  破坏性清场带 5 秒二次确认  |  全部操作经服务端校验");
    ImGui::End();
    return backClicked;
}

} // namespace in4
