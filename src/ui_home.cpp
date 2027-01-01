#include "ui_home.h"
#include "in4_net.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace in4 {

namespace {

struct DirCard {
    const char* kicker;
    const char* title;
    const char* desc;
    const char* cmdHint;
    bool        ready;
    PanelId     target;
    bool        adminOnly;
};

} // namespace

void RenderHomePanel(const ShopCatalog& shopCat,
                     const UltCatalog& ultCat,
                     AppState& state,
                     double nowSec,
                     SendCmdFn sendCmd,
                     bool* requestClose,
                     unsigned int blurTexId) {
    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    if (!BeginShdGlassWindow("##in4_home_dir", blurTexId, wx, wy, ww, wh)) {
        ImGui::End();
        return;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    const char* pillTxt = state.connected
        ? UiTr("桥接已连接 v6", "Bridge Online v6")
        : UiTr("等待握手 (.in4_hello 1)", "Awaiting Handshake");
    ImU32 pillBg  = state.connected ? GlassCol(46, 204, 113, 0.90f) : GlassCol(245, 130, 31, 0.20f);
    ImU32 pillBdr = state.connected ? theme::kGreen : theme::kOrange;
    ImU32 pillCol = state.connected ? theme::kTextDark : theme::kAmber;

    std::string rightBadge;
    if (state.buy.valid) {
        std::string raw = std::to_string(state.buy.money < 0 ? 0 : state.buy.money);
        std::string fmt = "$";
        int n = static_cast<int>(raw.size());
        for (int i = 0; i < n; ++i) {
            if (i > 0 && (n - i) % 3 == 0) fmt.push_back(',');
            fmt.push_back(raw[i]);
        }
        rightBadge = fmt;
    } else {
        rightBadge = "$---";
    }

    bool switchBridge = false;
    const char* switchLbl = state.connected
        ? UiTr("切回原版菜单", "Classic Menu")
        : UiTr("启用图形菜单", "Enable UI");
    DrawShdPanelHeader(dl, innerLeft, innerRight, ImGui::GetCursorScreenPos().y,
                       "SHD // IN4 TERMINAL DIRECTORY", UiTr("主目录", "Directory"),
                       false,
                       pillTxt, pillBg, pillBdr, pillCol,
                       rightBadge.c_str(), theme::kAmber,
                       requestClose,
                       "关闭 [O]",
                       switchLbl,
                       &switchBridge);
    if (switchBridge && sendCmd) {
        if (state.connected) {
            state.userOptedOut = true;
            state.connected = false;
            const std::string cmd = EncodeHelloCmd(false);
            sendCmd(cmd.c_str());
            if (requestClose) *requestClose = true;
        } else {
            state.userOptedOut = false;
            const std::string cmd = EncodeHelloCmd(true);
            sendCmd(cmd.c_str());
        }
    }

    // Directory intro line
    ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextMuted);
    ImGui::TextUnformatted(UiTr("选择要进入的功能模块（所有子菜单左上角均可「<- 返回目录」，聊天指令也可直达）：",
                                "Select a module (all sub-pages have a \"<- Home\" button; chat commands also jump directly):"));
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(innerW, ShdS(6.0f)));

    std::vector<DirCard> cards = {
        { "BLACK MESA ARMORY",   UiTr("黑山商店", "Black Mesa Armory"),
          UiTr("28 件武器/补给、核心套装、全图鉴满配、重买与幸运骰子", "28 weapons/supplies, kits, full loadout, rebuy & RTD"),
          "!buy", true, PanelId::Buy, false },
        { "ULTIMATE LOADOUT",    UiTr("武器大招终端", "Ultimate Loadout"),
          UiTr("28 把武器 × 3 种大招可视化选择、手持高亮与自动装备开关", "28 weapons x 3 ultimates, held highlight & auto-equip"),
          "!ult", true, PanelId::Ult, false },
        { "AWAKENING TERMINAL",  UiTr("觉醒进度与设置", "Awakening Terminal"),
          UiTr("28 把武器五阶觉醒进度、冠名等级、HUD/弹道开关与 R 键模式", "5-tier weapon awakening progress, HUD/FX toggles & R-key mode"),
          "!aw", true, PanelId::Aw, false },
        { "WEAPON MASTERY",      UiTr("武器专精 & 纪录", "Weapon Mastery"),
          UiTr("18 组专精进度、19 项特效与外观、个人战绩纪录", "18 mastery groups, 19 FX/skins & lifetime records"),
          "!wm / !fx", true, PanelId::Wm, false },
        { "PRESTIGE & SKILLS",   UiTr("经验值与转生", "Prestige & Skills"),
          UiTr("等级进度、转生强化血甲上限（300）与 11 大转生技能", "Level progress, HP/AP cap upgrades (300) & 11 prestige skills"),
          "!xp", true, PanelId::Xp, false },
        { "UTILITY & EVENTS",    UiTr("常用工具与玩法", "Utility & Events"),
          UiTr("幸运骰子、夜视、音效、存读点、传送、怪潮事件与投票", "RTD, night vision, FX, save/load, goto, events & map vote"),
          "!rtd / !goto", true, PanelId::Tools, false },
        { "ADMIN CONSOLE",       UiTr("管理员命令", "Admin Console"),
          UiTr("暗黑怪潮 (!farm)、导演事件 (!event) 与清场二次确认", "DarkRealm (!farm), director events (!event) & safe clear"),
          "ADMIN", true, PanelId::Farm, true },
    };
    if (state.connected && state.hasUmenuCap && state.umenu.ready) {
        cards.push_back({ "UNIVERSAL MENU", UiTr("通用扩展菜单", "Universal Menu"),
                          UiTr("服务端动态下发的通用声明式菜单与实时变量面板", "Server-pushed declarative menu & live variable dashboard"),
                          "!menu", true, PanelId::Universal, false });
    } else if (!state.connected) {
        cards.push_back({ "UNIVERSAL MODE", UiTr("打开通用菜单", "Open Universal Menu"),
                          UiTr("切换到全服通用菜单（其他服务器同样可用）", "Switch to universal menu (works on any server)"),
                          "UNIVERSAL", true, PanelId::Universal, false });
    }

    (void)shopCat;
    (void)ultCat;

    int visibleCount = 0;
    for (const auto& c : cards) {
        if (c.adminOnly && !state.IsAdmin()) continue;
        ++visibleCount;
    }

    const float footerH = ShdS(40.0f);
    const float bodyH = std::max(ShdS(200.0f), ImGui::GetContentRegionAvail().y - footerH);
    ImGui::BeginChild("##home_grid", ImVec2(innerW, bodyH), false);

    const float gridW = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(12.0f);
    const int cols = 2;
    const int rows = std::max(1, (visibleCount + cols - 1) / cols);
    const float cardW = (gridW - gap * (cols - 1)) / cols;
    const float fitCardH = std::floor((bodyH - gap * (rows - 1) - ShdS(4.0f)) / static_cast<float>(rows));
    const float cardH = std::clamp(fitCardH, ShdS(102.0f), ShdS(146.0f));
    const float padTop = std::max(ShdS(10.0f), std::floor((cardH - ShdS(92.0f)) * 0.5f));
    const float padLeft = ShdS(16.0f);
    const float barW = std::max(3.0f, ShdS(4.0f));

    ImDrawList* cdl = ImGui::GetWindowDrawList();
    int placed = 0;

    for (const auto& c : cards) {
        if (c.adminOnly && !state.IsAdmin()) continue;

        if (placed % cols != 0) ImGui::SameLine(0.0f, gap);
        ImGui::PushID(c.title);

        ImVec2 cp = ImGui::GetCursorScreenPos();
        ImVec2 cMax(cp.x + cardW, cp.y + cardH);

        if (!c.ready) ImGui::BeginDisabled();
        bool clicked = ImGui::InvisibleButton("##card", ImVec2(cardW, cardH));
        bool hovered = c.ready && ImGui::IsItemHovered();
        if (!c.ready) ImGui::EndDisabled();

        ImU32 bg = hovered
            ? GlassCol(245, 130, 31, 0.16f)
            : (c.ready ? GlassCol(245, 130, 31, 0.06f) : GlassCol(16, 20, 26, 0.22f));
        ImU32 bdr = hovered ? theme::kOrange : (c.ready ? IM_COL32(245, 130, 31, 175) : theme::kHairline);
        ImU32 bar = c.ready ? (c.adminOnly ? theme::kRed : theme::kOrange) : theme::kHairline;

        cdl->AddRectFilled(cp, cMax, bg);
        cdl->AddRectFilled(cp, ImVec2(cp.x + barW, cMax.y), bar);
        cdl->AddRect(cp, cMax, bdr, 0.0f, 0, hovered ? std::max(1.5f, ShdS(1.5f)) : 1.0f);

        cdl->AddText(ImVec2(cp.x + padLeft, cp.y + padTop), c.ready ? bar : theme::kTextMuted, c.kicker);

        // Status badge top-right
        const char* statusTxt = c.ready ? UiTr("可用", "Ready") : UiTr("后续接入", "Soon");
        float sw = CalcPillWidth(statusTxt);
        DrawAlignedPill(cdl, cMax.x - sw - ShdS(14.0f), cp.y + padTop + ShdS(10.0f), statusTxt,
                        c.ready ? GlassCol(46, 204, 113, 0.85f) : GlassCol(24, 30, 38, 0.65f),
                        c.ready ? theme::kGreen : theme::kHairline,
                        c.ready ? theme::kTextDark : theme::kTextMuted);

        cdl->AddText(ImVec2(cp.x + padLeft, cp.y + padTop + ShdS(24.0f)), c.ready ? theme::kTextMain : theme::kTextMuted, c.title);
        cdl->AddText(ImVec2(cp.x + padLeft, cp.y + padTop + ShdS(48.0f)), theme::kTextMuted, c.desc);
        cdl->AddText(ImVec2(cp.x + padLeft, cp.y + padTop + ShdS(70.0f)), c.ready ? theme::kAmber : theme::kTextMuted, c.cmdHint);

        if (clicked && c.ready) {
            state.activePanel = c.target;
        }

        ImGui::PopID();
        ++placed;
    }

    ImGui::EndChild();

    const float footY = ImGui::GetCursorScreenPos().y + ShdS(6.0f);
    DrawShdPanelFooter(dl, innerLeft, innerRight, footY, state, nowSec,
                       UiTr("[O]/[ESC] 关闭  |  !in4 off 切回经典菜单  |  仿 ProjectSvenDivision SHD 风格",
                            "[O]/[ESC] Close  |  !in4 off classic menu  |  SHD style inspired by ProjectSvenDivision"));
    ImGui::End();
}

} // namespace in4
