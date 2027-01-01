#include "ui_tools.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace in4 {

namespace {

double g_toolsCooldownUntil = 0.0;

struct ToolBtn {
    const char* label;
    const char* sub;
    const char* sayCmd;
    bool        closeAfter;
    ToolsNavAction navAction;
    ImU32       accent;
};

void FireToolCmd(AppState& state, double nowSec, SendCmdFn sendCmd, const ToolBtn& b, bool* requestClose, ToolsNavAction& outNav) {
    if (b.navAction != ToolsNavAction::None) {
        outNav = b.navAction;
        return;
    }
    if (!sendCmd || nowSec < g_toolsCooldownUntil) return;
    g_toolsCooldownUntil = nowSec + 0.30;
    std::string cmd = std::string("say ") + b.sayCmd;
    sendCmd(cmd.c_str());

    state.toast.active = true;
    state.toast.isError = false;
    state.toast.isWarn = false;
    state.toast.text = std::string("已发送: ") + b.sayCmd;
    state.toast.expireAt = nowSec + 2.5;

    if (b.closeAfter && requestClose) *requestClose = true;
}

void DrawSection(const char* title, const ToolBtn* btns, int count, int cols,
                 AppState& state, double nowSec, SendCmdFn sendCmd, bool* requestClose,
                 ToolsNavAction& outNav, float availW, int idBase) {
    ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", title);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float gap = ShdS(8.0f);
    const float cw = std::floor((availW - gap * (cols - 1)) / static_cast<float>(cols));
    const float ch = ShdS(54.0f);
    const float barW = std::max(3.0f, ShdS(3.0f));

    for (int i = 0; i < count; ++i) {
        if (i % cols != 0) ImGui::SameLine(0.0f, gap);
        ImGui::PushID(idBase + i);
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImVec2 pMax(p.x + cw, p.y + ch);

        bool clicked = ImGui::InvisibleButton("##tbtn", ImVec2(cw, ch));
        bool hovered = ImGui::IsItemHovered();

        ImU32 bg  = hovered ? GlassCol(245, 130, 31, 0.16f) : GlassCol(16, 20, 26, 0.26f);
        ImU32 bdr = hovered ? theme::kOrange : theme::kHairline;
        dl->AddRectFilled(p, pMax, bg);
        dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), hovered ? theme::kOrange : btns[i].accent);
        dl->AddRect(p, pMax, bdr, 0.0f, 0, hovered ? std::max(1.2f, ShdS(1.2f)) : 1.0f);

        dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + ShdS(8.0f)), hovered ? theme::kAmber : theme::kTextMain, btns[i].label);
        dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + ShdS(29.0f)), theme::kTextMuted, btns[i].sub);

        if (clicked) FireToolCmd(state, nowSec, sendCmd, btns[i], requestClose, outNav);
        ImGui::PopID();
    }
}

} // namespace

ToolsNavAction RenderToolsPanel(AppState& state,
                                size_t mapCount,
                                double nowSec,
                                SendCmdFn sendCmd,
                                bool* requestClose,
                                unsigned int blurTexId) {
    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    if (!BeginShdGlassWindow("##in4_tools_terminal", blurTexId, wx, wy, ww, wh)) {
        ImGui::End();
        return ToolsNavAction::None;
    }

    ToolsNavAction nav = ToolsNavAction::None;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    const char* pillTxt = state.connected ? "桥接已连接" : "独立可用 (聊天指令)";
    ImU32 pillBg  = state.connected ? GlassCol(46, 204, 113, 0.90f) : GlassCol(245, 130, 31, 0.20f);
    ImU32 pillBdr = state.connected ? theme::kGreen : theme::kOrange;
    ImU32 pillCol = state.connected ? theme::kTextDark : theme::kAmber;

    if (DrawShdPanelHeader(dl, innerLeft, innerRight, ImGui::GetCursorScreenPos().y,
                           "SHD // UTILITY & EVENTS", "常用工具与玩法",
                           true,
                           pillTxt, pillBg, pillBdr, pillCol,
                           "一键直达 · 服务端校验", theme::kTextMuted,
                           requestClose)) {
        nav = ToolsNavAction::BackToHome;
    }

    const float footerH = ShdS(38.0f);
    const float bodyH = std::max(ShdS(180.0f), ImGui::GetContentRegionAvail().y - footerH);
    ImGui::BeginChild("##tools_body", ImVec2(innerW, bodyH), false);
    const float aw = ImGui::GetContentRegionAvail().x;

    static const ToolBtn kMove[] = {
        { "幸运骰子 (!rtd)",   "免费 · 45s 冷却 / 20 效果", "!rtd",  false, ToolsNavAction::None, theme::kOrange },
        { "保存位置 (!s)",     "无冷却 · 阵亡可用",         "!s",    false, ToolsNavAction::None, theme::kGreen  },
        { "传送存点 (!p)",     "无冷却 · 瞬回存点",         "!p",    false, ToolsNavAction::None, theme::kGreen  },
        { "传送队友 (!goto)",  "自动关闭并打开选人菜单",    "!goto", true,  ToolsNavAction::None, theme::kAmber  },
        { "自动连跳 (!bhop)",  "切换个人自动连跳开关",      "!bhop", false, ToolsNavAction::None, theme::kOrange },
    };
    DrawSection("FORTUNE & MOVEMENT / 幸运骰子与机动传送", kMove, 5, 5, state, nowSec, sendCmd, requestClose, nav, aw, 100);
    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));

    static const ToolBtn kNv[] = {
        { "切换夜视 (!nv)",       "等效双击 F 开关",    "!nv",       false, ToolsNavAction::None, theme::kGreen  },
        { "关闭夜视 (!nv off)",   "立即关闭个人夜视",   "!nv off",   false, ToolsNavAction::None, theme::kHairline },
        { "自动补光 (!nv auto)",  "暗处自动柔和补光",   "!nv auto",  false, ToolsNavAction::None, theme::kAmber  },
        { "广域补光 (!nv wide)",  "扩大照明覆盖范围",   "!nv wide",  false, ToolsNavAction::None, theme::kAmber  },
        { "仅提亮 (!nv clear)",   "纯净高亮无泛光",     "!nv clear", false, ToolsNavAction::None, theme::kAmber  },
    };
    DrawSection("NIGHT VISION / 个人夜视仪（也可双击 F）", kNv, 5, 5, state, nowSec, sendCmd, requestClose, nav, aw, 200);
    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));

    static const ToolBtn kSfx[] = {
        { "音效总开关 (!sfx)",      "启用/静音全部提示音", "!sfx",        false, ToolsNavAction::None, theme::kOrange },
        { "命中音 (!sfx hit)",      "切换命中反馈音效",    "!sfx hit",    false, ToolsNavAction::None, theme::kAmber  },
        { "击杀音 (!sfx kill)",     "切换击杀提示音效",    "!sfx kill",   false, ToolsNavAction::None, theme::kAmber  },
        { "连杀音 (!sfx streak)",   "切换连杀播报音效",    "!sfx streak", false, ToolsNavAction::None, theme::kAmber  },
        { "试听音效 (!sfx test)",   "播放一次测试音效",    "!sfx test",   false, ToolsNavAction::None, theme::kGreen  },
    };
    DrawSection("AUDIO FEEDBACK / 个人击杀与命中音效", kSfx, 5, 5, state, nowSec, sendCmd, requestClose, nav, aw, 300);
    ImGui::Dummy(ImVec2(aw, ShdS(8.0f)));

    char nomLabel[64];
    if (mapCount > 0) std::snprintf(nomLabel, sizeof(nomLabel), "提名地图 (nom · %u图)", static_cast<unsigned>(mapCount));
    else std::snprintf(nomLabel, sizeof(nomLabel), "提名地图 (nom)");

    const ToolBtn kWorld[] = {
        { nomLabel,                  "打开图形化搜索提名面板", "",        false, ToolsNavAction::OpenMaps, theme::kGreen  },
        { "换图投票 (rtv)",          "沿用经典文字投票菜单",   "rtv",     true,  ToolsNavAction::None,     theme::kRed    },
        { "取消投票 (unrtv)",        "撤回当前换图投票",       "unrtv",   false, ToolsNavAction::None,     theme::kAmber  },
        { "挂机状态 (!afk)",         "查询活跃与挂机人数",     "!afk",    false, ToolsNavAction::None,     theme::kOrange },
        { "导演事件 (!event)",       "查看当前事件与倒计时",   "!event",  false, ToolsNavAction::None,     theme::kAmber  },
        { "怪物血条 (!hpbar)",       "查看头顶血条状态",       "!hpbar",  false, ToolsNavAction::None,     theme::kHairline },
        { "在线等级榜 (!xp top)",    "查看当前玩家等级排行",   "!xp top", false, ToolsNavAction::None,     theme::kGreen  },
        { "暗黑怪潮管理 (!farm)",    "管理员控制台 (二次鉴权)", "",       false, ToolsNavAction::OpenFarm, theme::kRed    },
    };
    DrawSection("WORLD & VOTE / 地图提名、投票与战场管理", kWorld, 8, 4, state, nowSec, sendCmd, requestClose, nav, aw, 400);

    ImGui::EndChild();

    const float footY = ImGui::GetCursorScreenPos().y + ShdS(6.0f);
    DrawShdPanelFooter(dl, innerLeft, innerRight, footY, state, nowSec,
                       "[O]/[ESC] 关闭  |  提名地图已图形化支持搜索  |  RTV 保持经典文字投票");
    ImGui::End();
    return nav;
}

} // namespace in4
