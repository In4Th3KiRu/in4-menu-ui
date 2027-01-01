// plugin_main.cpp — MetaHookSv IPluginsV4 Client Plugin for In4 UI (v2.0.0: Home + !buy + !ult)
// Completely isolated from ProjectSvenDivision:
//   - Independent protocol prefix: \x01IN4| (passes \x01SDIV| and all other TextMsg straight through)
//   - Independent handshake cmd:   .in4_hello 1
//   - Independent ImGuiContext*    (statically compiled Dear ImGui, IniFilename = nullptr)
//   - Independent local config:    in4_ui.cfg (blurEnabled, glassAlpha, hotkey)
//   - Default hotkey:              O (0x4F), configurable via cvar `in4_ui_key` (never steals Home)
//   - Render backend:              Dear ImGui OpenGL3 + ShdBackdropBlur (SvenDivision SHD glass style)

#include <metahook.h>
#include <cvardef.h>
#include <GL/gl.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>

#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_opengl3.h>

#include "catalog_loader.h"
#include "imgui_scope.h"
#include "in4_config.h"
#include "in4_input.h"
#include "in4_net.h"
#include "in4_state.h"
#include "shd_blur.h"
#include "shd_theme.h"
#include "ui_aw.h"
#include "ui_buy.h"
#include "ui_farm.h"
#include "ui_home.h"
#include "ui_maps.h"
#include "ui_tools.h"
#include "ui_ult.h"
#include "ui_wm.h"
#include "ui_xp.h"

mh_interface_t*  g_pInterface   = nullptr;
cl_enginefunc_t  gEngfuncs      = {};
metahook_api_t*  g_pMetaHookAPI = nullptr;
mh_enginesave_t* g_pMetaSave    = nullptr;
cl_exportfuncs_t gExportfuncs   = {};

namespace {

constexpr int    kHudPrintConsole             = 2;
constexpr int    kKeyEscape                   = 27;
constexpr int    kKeyF1                       = 135;
constexpr GLenum kGL_DRAW_FRAMEBUFFER         = 0x8CA9;
constexpr GLenum kGL_DRAW_FRAMEBUFFER_BINDING = 0x8CA6;

using SwapBuffersFn       = BOOL(WINAPI*)(HDC);
using GlBindFramebufferFn = void(APIENTRY*)(GLenum, GLuint);
using SdlSetRelMouseFn    = int(__cdecl*)(int);
using SdlGetRelMouseFn    = int(__cdecl*)(void);

HMODULE             g_selfModule        = nullptr;
hook_t*             g_gdiSwapHook       = nullptr;
hook_t*             g_wglSwapHook       = nullptr;
SwapBuffersFn       g_origGdiSwap       = nullptr;
SwapBuffersFn       g_origWglSwap       = nullptr;
pfnUserMsgHook      g_origTextMsg       = nullptr;
cvar_t*             g_cvHotkey          = nullptr;
GlBindFramebufferFn g_glBindFramebuffer = nullptr;
bool                g_glProcsLoaded     = false;

SdlSetRelMouseFn  g_sdlSetRelMouse  = nullptr;
SdlGetRelMouseFn  g_sdlGetRelMouse  = nullptr;
bool              g_sdlChecked      = false;
bool              g_savedRelMouse   = false;
int               g_cursorAdded     = 0;

in4::ShopCatalog      g_catalog;
in4::UltCatalog       g_ultCatalog;
in4::AwCatalog        g_awCatalog;
in4::WmCatalog        g_wmCatalog;
in4::XpCatalog        g_xpCatalog;
in4::MapCatalog       g_mapCatalog;
in4::FarmCatalog      g_farmCatalog;
in4::UiConfig         g_uiConfig;
in4::AppState         g_state;
in4::ShdBackdropBlur  g_backdropBlur;
ImGuiContext*         g_in4Ctx           = nullptr;
HWND                  g_gameHwnd         = nullptr;
WNDPROC               g_origWndProc      = nullptr;
bool                  g_imguiReady       = false;
bool                  g_catalogLoaded    = false;
bool                  g_ultLoaded        = false;
bool                  g_awLoaded         = false;
bool                  g_wmLoaded         = false;
bool                  g_xpLoaded         = false;
bool                  g_mapsLoaded       = false;
bool                  g_farmLoaded       = false;
bool                  g_userMsgHooked    = false;
bool                  g_gdiSwapSeen      = false;
bool                  g_wglSwapSeen      = false;
bool                  g_hudRedrawSeen    = false;
int                   g_hudRedrawSkip    = 0;
int                   g_toggleHlKey      = 'o';
float                 g_bakedFontPx      = 16.0f;
std::string           g_dllDir;
std::string           g_catalogPathUsed;
std::string           g_ultPathUsed;
std::string           g_awPathUsed;
std::string           g_wmPathUsed;
std::string           g_xpPathUsed;
std::string           g_mapsPathUsed;
std::string           g_farmPathUsed;
std::string           g_configPath;
std::string           g_bootLogPath;

double NowSec() {
    using clock = std::chrono::steady_clock;
    static const auto t0 = clock::now();
    return std::chrono::duration<double>(clock::now() - t0).count();
}

void EnsureDllDir() {
    if (!g_dllDir.empty() || !g_selfModule) return;
    char dllPath[MAX_PATH] = {};
    if (GetModuleFileNameA(g_selfModule, dllPath, MAX_PATH) > 0) {
        std::string dir(dllPath);
        size_t slash = dir.find_last_of("\\/");
        if (slash != std::string::npos) dir.resize(slash + 1);
        g_dllDir = dir;
        g_configPath = g_dllDir + "in4_ui.cfg";
        g_bootLogPath = g_dllDir + "in4_ui_boot.log";
    }
}

void BootLog(const char* msg) {
    EnsureDllDir();
    if (g_bootLogPath.empty() || !msg) return;
    FILE* f = std::fopen(g_bootLogPath.c_str(), "ab");
    if (!f) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    std::fprintf(f, "[%02u:%02u:%02u.%03u] %s\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
    std::fclose(f);
}

void ResetBootLog() {
    EnsureDllDir();
    if (g_bootLogPath.empty()) return;
    FILE* f = std::fopen(g_bootLogPath.c_str(), "wb");
    if (f) std::fclose(f);
}

void ConPrint(const char* msg) {
    if (gEngfuncs.Con_Printf && msg) {
        gEngfuncs.Con_Printf("%s", msg);
    }
}

void SaveConfigIfDirty() {
    auto& prefs = in4::GetShdThemePrefs();
    if (!prefs.dirty || g_configPath.empty()) return;
    prefs.dirty = false;
    g_uiConfig.blurEnabled = prefs.blurEnabled;
    g_uiConfig.glassAlpha = prefs.glassAlpha;
    in4::SaveUiConfig(g_configPath, g_uiConfig);
}

void ResolveSdlProcsOnce() {
    if (g_sdlChecked) return;
    g_sdlChecked = true;
    HMODULE hSdl = GetModuleHandleA("SDL2.dll");
    if (!hSdl) return;
    g_sdlSetRelMouse = reinterpret_cast<SdlSetRelMouseFn>(GetProcAddress(hSdl, "SDL_SetRelativeMouseMode"));
    g_sdlGetRelMouse = reinterpret_cast<SdlGetRelMouseFn>(GetProcAddress(hSdl, "SDL_GetRelativeMouseMode"));
}

void ResolveGlProcsOnce() {
    if (g_glProcsLoaded) return;
    g_glProcsLoaded = true;
    g_glBindFramebuffer = reinterpret_cast<GlBindFramebufferFn>(wglGetProcAddress("glBindFramebuffer"));
}

void EngineSendClientCmd(const char* cmd) {
    if (!cmd || !cmd[0] || !gEngfuncs.pfnClientCmd) return;
    char buf[192];
    std::snprintf(buf, sizeof(buf), "%s\n", cmd);
    gEngfuncs.pfnClientCmd(buf);
}

void EngineReleaseMouseOnce() {
    ResolveSdlProcsOnce();
    if (g_sdlGetRelMouse && g_sdlSetRelMouse) {
        g_savedRelMouse = (g_sdlGetRelMouse() != 0);
        if (g_savedRelMouse) g_sdlSetRelMouse(0);
    }
    if (gExportfuncs.IN_DeactivateMouse) {
        gExportfuncs.IN_DeactivateMouse();
    }
    ClipCursor(nullptr);
    int safety = 0;
    while (safety < 8 && ShowCursor(TRUE) < 0) {
        ++g_cursorAdded;
        ++safety;
    }
    if (safety == 0) {
        ShowCursor(FALSE);
    } else {
        ++g_cursorAdded;
    }
    SetCursor(LoadCursorA(nullptr, IDC_ARROW));
}

void EngineCaptureMouseOnce() {
    while (g_cursorAdded > 0) {
        ShowCursor(FALSE);
        --g_cursorAdded;
    }
    if (g_savedRelMouse && g_sdlSetRelMouse) {
        g_sdlSetRelMouse(1);
        g_savedRelMouse = false;
    }
    if (g_gameHwnd) {
        RECT r{};
        if (GetClientRect(g_gameHwnd, &r)) {
            POINT c{ (r.right - r.left) / 2, (r.bottom - r.top) / 2 };
            ClientToScreen(g_gameHwnd, &c);
            SetCursorPos(c.x, c.y);
        }
    }
    if (gExportfuncs.IN_ActivateMouse) {
        gExportfuncs.IN_ActivateMouse();
    }
    SaveConfigIfDirty();
}

void OnPanelOpenEdge() {
    if (g_state.connected) {
        const std::string cmd = in4::EncodeSyncCmd("all");
        EngineSendClientCmd(cmd.c_str());
    } else if (!g_state.userOptedOut) {
        const std::string hello = in4::EncodeHelloCmd(true);
        EngineSendClientCmd(hello.c_str());
    }
}

void ApplyHotkeyString(const std::string& raw) {
    uint32_t vk = in4::kDefaultHotkey;
    int hlKey = 'o';
    std::string k = raw;
    std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    if (k == "HOME") {
        ConPrint("[In4UI] Hotkey HOME is reserved; keeping O.\n");
        k = "O";
    } else if (k.size() == 1 && ((k[0] >= 'A' && k[0] <= 'Z') || (k[0] >= '0' && k[0] <= '9'))) {
        vk = static_cast<uint32_t>(k[0]);
        hlKey = static_cast<int>(std::tolower(static_cast<unsigned char>(k[0])));
    } else if (k.size() >= 2 && k[0] == 'F') {
        int fn = std::atoi(k.c_str() + 1);
        if (fn >= 1 && fn <= 12) {
            vk = static_cast<uint32_t>(VK_F1 + (fn - 1));
            hlKey = kKeyF1 + (fn - 1);
        }
    }
    g_toggleHlKey = hlKey;
    in4::SetToggleVk(vk);
    g_uiConfig.hotkey = k;
}

void RefreshHotkeyFromCvar() {
    if (g_cvHotkey && g_cvHotkey->string && g_cvHotkey->string[0]) {
        std::string next(g_cvHotkey->string);
        if (next != g_uiConfig.hotkey) {
            ApplyHotkeyString(next);
            if (!g_configPath.empty()) in4::SaveUiConfig(g_configPath, g_uiConfig);
        }
    }
}

void LoadCatalogsNextToDll() {
    EnsureDllDir();
    if (g_dllDir.empty()) return;

    const std::string shopCandidates[] = {
        g_dllDir + "shop_v1.json",
        g_dllDir + "catalog\\shop_v1.json",
        g_dllDir + "in4_ui\\shop_v1.json",
        g_dllDir + "in4_ui\\catalog\\shop_v1.json",
    };
    g_catalogLoaded = false;
    g_catalogPathUsed.clear();
    for (const auto& path : shopCandidates) {
        std::string err;
        if (in4::LoadShopCatalogFromFile(path, g_catalog, err)) {
            g_catalogLoaded = true;
            g_catalogPathUsed = path;
            break;
        }
    }

    const std::string ultCandidates[] = {
        g_dllDir + "ult_v1.json",
        g_dllDir + "catalog\\ult_v1.json",
        g_dllDir + "in4_ui\\ult_v1.json",
        g_dllDir + "in4_ui\\catalog\\ult_v1.json",
    };
    g_ultLoaded = false;
    g_ultPathUsed.clear();
    for (const auto& path : ultCandidates) {
        std::string err;
        if (in4::LoadUltCatalogFromFile(path, g_ultCatalog, err)) {
            g_ultLoaded = true;
            g_ultPathUsed = path;
            break;
        }
    }

    const std::string awCandidates[] = {
        g_dllDir + "aw_v1.json",
        g_dllDir + "catalog\\aw_v1.json",
        g_dllDir + "in4_ui\\aw_v1.json",
        g_dllDir + "in4_ui\\catalog\\aw_v1.json",
    };
    g_awLoaded = false;
    g_awPathUsed.clear();
    for (const auto& path : awCandidates) {
        std::string err;
        if (in4::LoadAwCatalogFromFile(path, g_awCatalog, err)) {
            g_awLoaded = true;
            g_awPathUsed = path;
            break;
        }
    }

    const std::string wmCandidates[] = {
        g_dllDir + "wm_v1.json",
        g_dllDir + "catalog\\wm_v1.json",
        g_dllDir + "in4_ui\\wm_v1.json",
        g_dllDir + "in4_ui\\catalog\\wm_v1.json",
    };
    g_wmLoaded = false;
    g_wmPathUsed.clear();
    for (const auto& path : wmCandidates) {
        std::string err;
        if (in4::LoadWmCatalogFromFile(path, g_wmCatalog, err)) {
            g_wmLoaded = true;
            g_wmPathUsed = path;
            break;
        }
    }

    const std::string xpCandidates[] = {
        g_dllDir + "xp_v1.json",
        g_dllDir + "catalog\\xp_v1.json",
        g_dllDir + "in4_ui\\xp_v1.json",
        g_dllDir + "in4_ui\\catalog\\xp_v1.json",
    };
    g_xpLoaded = false;
    g_xpPathUsed.clear();
    for (const auto& path : xpCandidates) {
        std::string err;
        if (in4::LoadXpCatalogFromFile(path, g_xpCatalog, err)) {
            g_xpLoaded = true;
            g_xpPathUsed = path;
            break;
        }
    }

    const std::string mapCandidates[] = {
        g_dllDir + "maps_v1.json",
        g_dllDir + "catalog\\maps_v1.json",
        g_dllDir + "in4_ui\\maps_v1.json",
        g_dllDir + "in4_ui\\catalog\\maps_v1.json",
    };
    g_mapsLoaded = false;
    g_mapsPathUsed.clear();
    for (const auto& path : mapCandidates) {
        std::string err;
        if (in4::LoadMapCatalogFromFile(path, g_mapCatalog, err)) {
            g_mapsLoaded = true;
            g_mapsPathUsed = path;
            break;
        }
    }

    const std::string farmCandidates[] = {
        g_dllDir + "farm_v1.json",
        g_dllDir + "catalog\\farm_v1.json",
        g_dllDir + "in4_ui\\farm_v1.json",
        g_dllDir + "in4_ui\\catalog\\farm_v1.json",
    };
    g_farmLoaded = false;
    g_farmPathUsed.clear();
    for (const auto& path : farmCandidates) {
        std::string err;
        if (in4::LoadFarmCatalogFromFile(path, g_farmCatalog, err)) {
            g_farmLoaded = true;
            g_farmPathUsed = path;
            break;
        }
    }
}

void LoadCjkFontLocked(float bakeFontPx) {
    ImGuiIO& io = ImGui::GetIO();
    const char* candidates[] = {
        "C:\\Windows\\Fonts\\msyh.ttc",
        "C:\\Windows\\Fonts\\simhei.ttf",
        "C:\\Windows\\Fonts\\arialuni.ttf",
    };

    static ImVector<ImWchar> s_customRanges;
    s_customRanges.clear();
    ImFontGlyphRangesBuilder builder;
    builder.AddRanges(io.Fonts->GetGlyphRangesChineseSimplifiedCommon());

    for (const auto& c : g_catalog.categories) builder.AddText(c.name.c_str());
    for (const auto& it : g_catalog.items) {
        builder.AddText(it.name.c_str());
        builder.AddText(it.ammo.c_str());
        builder.AddText(it.tag.c_str());
    }
    for (const auto& g : g_ultCatalog.guns) {
        builder.AddText(g.name.c_str());
        builder.AddText(g.groupName.c_str());
        for (int s = 0; s < 3; ++s) {
            builder.AddText(g.ults[s].name.c_str());
            builder.AddText(g.ults[s].brief.c_str());
        }
    }
    for (const auto& g : g_awCatalog.guns) {
        builder.AddText(g.name.c_str());
        builder.AddText(g.crown.c_str());
        for (int s = 0; s < 5; ++s) {
            builder.AddText(g.stages[s].c_str());
        }
    }
    for (const auto& sk : g_wmCatalog.skills) {
        builder.AddText(sk.name.c_str());
        builder.AddText(sk.detail.c_str());
    }
    for (const auto& s : g_wmCatalog.fxLabels) builder.AddText(s.c_str());
    for (const auto& s : g_wmCatalog.fxPresets) builder.AddText(s.c_str());
    for (const auto& s : g_wmCatalog.fxSkins) builder.AddText(s.c_str());
    for (const auto& s : g_wmCatalog.milestones) builder.AddText(s.c_str());
    for (const auto& sk : g_xpCatalog.skills) {
        builder.AddText(sk.shortName.c_str());
        builder.AddText(sk.brief.c_str());
    }
    for (const auto& a : g_xpCatalog.auras) builder.AddText(a.c_str());
    for (const auto& c : g_mapCatalog.categories) builder.AddText(c.name.c_str());
    for (const auto& s : g_farmCatalog.features) builder.AddText(s.c_str());
    for (const auto& s : g_farmCatalog.tuning) builder.AddText(s.c_str());
    for (const auto& s : g_farmCatalog.traits) builder.AddText(s.c_str());
    for (const auto& e : g_farmCatalog.events) {
        builder.AddText(e.name.c_str());
        builder.AddText(e.desc.c_str());
    }
    builder.AddText(
        "总览与事件玩法开关难度调整词条开关活怪上限实体占用世界进度混沌血月峰值帧负载"
        "常规补检本图禁用已暂停低负载狂潮新版生效旧版伤害全局系数细项慎用一键清除敌怪并"
        "克制死亡神话娱乐关基础"
        "专精管理选择要清零的在线玩家刷新列表当前选中全服暂未收到可点或手动输编号指定"
        "组武器清除选中清空该目标全部对应觉醒立即写盘仅作用于服务端会再次校验权限说明"
    );
    builder.AddText(
        "共张可提名地图保持经典文字投票随机提名取消我的查看已发起搜地图名例如英文关键词实时过滤没有找到匹配换个试试"
        "管理员控制台已鉴权服务端二次保护清场怪潮模式切换停刷并清理剩余恢复按上次低压力适合人少轻松刷图标准默认强度狂暴高密度"
        "状态统计输出存活精英列出位置词条图鉴娱乐趣味仅保留战斗动态难度调节完整菜单导演事件自动暂停触发号破坏性指令带秒二次确认"
        "沿用战场管理图形化支持针锋相对蓝色行动官方精选社区扩展"
        "主线挂机状态取消撤票换图延迟保护延长倒计时立即预设默认开启关闭再次确认挑战增益空袭泄漏断电惊魂异常赏金礼盒纳米修复弹药狂潮"
        "撤回活跃人数查询"
        "玩家数据管理实时编辑与网页一致重新读取数值同步中次数金币上限发放万红包恢复重置临时免停大招装饰特效保底离线参数无效应用目标觉"
    );
    builder.AddText(
        "经验值与转生等级转生币立即需保留全部技能漏斗池强化血量护甲最大生命档已满级"
        "近期条击杀记录称号与光环见习新星精英战神传说神话聊天前缀生效关闭武器觉醒色五觉幻彩购买解锁已启用点击"
        "独立聊天指令一键直达幸运骰子机动传送免费效果保存位置无冷却阵亡传送存点瞬回队友自动打开选人菜单"
        "连跳个人夜视仪等效双击暗处柔和补光扩大照明覆盖范围纯净高亮无泛光音效静音反馈播报试听暗黑怪潮"
        "刷怪状态难度精英词条存活导演事件倒计时怪物血条头顶在线等级榜排行换图投票提名地图池已发送原插件"
    );
    builder.AddText(
        "专精进度分组特效设置个人战绩武器面板击杀连杀提示满级本图有效最高瞬杀单击秒伤最快"
        "恢复默认档位光环外观未达到额外觉醒点要求的武器自动回退彩虹渐变彩色弹道近战刀光枪口闪光"
        "战斗反馈细分开关成长中杀"
    );
    builder.AddText(
        "主目录返回目录黑山商店武器大招终端觉醒商店进度与设置武器专精纪录经验值与转生常用工具与玩法管理员命令"
        "切回原版菜单启用图形"
        "觉醒面板弹道特效单击双击长按定位手持全部已觉醒五觉收藏未觉冠名终极分距已达成进行中未达成前往该武器晋升"
        "可用后续接入仅管理员可见双击释放手持未识别定位当前未满级满级解锁三觉五觉全解要求此招已装备"
        "自动装备最高档技能结束后切换继承原冷却持续冷却"
        "黑山军火终端等待握手图鉴版本不匹配请回退桥接已连接赏金折关闭"
        "当前处于阵亡状态复活后方可购买装备可正常浏览筛选"
        "高火力神装核心套装含满弹血甲全图鉴满配全部武器一键重买暂无购买记录"
        "幸运骰子免费主战枪械重火力特殊补给装备搜索武器分组标签"
        "格洛克手枪左轮沙漠之鹰冲锋枪双持霰弹枪突击步枪榴弹连发狙击枪爆炸十字弩"
        "轻机枪转轮加特林火箭筒高斯粒子炮胶子光束炮蜂巢枪电击步枪孢子发射器传送蛇鲨虫群"
        "医疗包瞬间护甲适配觉醒上限长跳模块藤壶钩爪手雷炸弹绊雷撬棍管钳近战"
        "热键经典开关毛玻璃透明度仿风格选择要进入的功能模块所有子菜单左上角均可聊天指令也可直达"
        "购买成功金币不足未取得有效暂时无法消费无效的商品编号操作过快稍后再试已触发未知返回状态"
        "尚未解锁该大招大招释放期间不可切换无效的大招参数已开启已关闭"
        "经济调整调试与难度管理服务端二次鉴权外观皮肤切换个人战斗特效战绩等级强化血甲常用快捷键"
    );
    builder.BuildRanges(&s_customRanges);

    for (const char* path : candidates) {
        DWORD attr = GetFileAttributesA(path);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            if (io.Fonts->AddFontFromFileTTF(path, bakeFontPx, nullptr, s_customRanges.Data)) {
                g_bakedFontPx = bakeFontPx;
                char msg[128];
                std::snprintf(msg, sizeof(msg), "Loaded CJK font OK (baked=%.0fpx)", bakeFontPx);
                BootLog(msg);
                return;
            }
        }
    }
    g_bakedFontPx = 13.0f;
    io.Fonts->AddFontDefault();
}

void EnsureImGuiInit(HWND hwnd) {
    if (g_imguiReady || !hwnd) return;
    g_gameHwnd = hwnd;

    RECT initRc{};
    GetClientRect(hwnd, &initRc);
    const float initW = static_cast<float>(std::max<LONG>(640, initRc.right - initRc.left));
    const float initH = static_cast<float>(std::max<LONG>(480, initRc.bottom - initRc.top));
    float ipx = 0.0f, ipy = 0.0f, ipw = 0.0f, iph = 0.0f;
    in4::GetMainPanelRect(initW, initH, ipx, ipy, ipw, iph);
    const float initScale = in4::ComputeUiScale(ipw, iph);
    const float bakeFontPx = std::clamp(std::floor(16.0f * initScale + 0.5f), 16.0f, 28.0f);

    const char* glVer = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const char* glRen = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    {
        char info[256];
        std::snprintf(info, sizeof(info), "GL: ver='%s' renderer='%s' vp=%.0fx%.0f panel=%.0fx%.0f scale=%.2f",
                      glVer ? glVer : "NULL", glRen ? glRen : "NULL", initW, initH, ipw, iph, initScale);
        BootLog(info);
    }

    g_in4Ctx = ImGui::CreateContext(nullptr);
    bool gl3Ok = false;
    {
        in4::ScopedImGuiContext scope(g_in4Ctx);
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        in4::ApplySdivTacticalTheme();
        LoadCjkFontLocked(bakeFontPx);
        in4::SyncShdUiScale(ipw, iph, g_bakedFontPx);
        ImGui_ImplWin32_Init(hwnd);
        gl3Ok = ImGui_ImplOpenGL3_Init(nullptr);
    }

    g_origWndProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(in4::In4WndProc))
    );

    in4::InputCallbacks cb;
    cb.isGameInputFree = nullptr;
    cb.releaseMouse    = &EngineReleaseMouseOnce;
    cb.captureMouse    = &EngineCaptureMouseOnce;
    cb.onOpenEdge      = &OnPanelOpenEdge;
    in4::InitInput(hwnd, g_origWndProc, g_in4Ctx, in4::kDefaultHotkey, cb);
    ApplyHotkeyString(g_uiConfig.hotkey);
    g_imguiReady = true;
    BootLog(gl3Ok ? "EnsureImGuiInit: READY (v2.0 GL3)" : "EnsureImGuiInit: GL3 FAILED");
}

void ShutdownImGui() {
    if (!g_imguiReady) return;
    SaveConfigIfDirty();
    in4::ShutdownInput();
    g_backdropBlur.Shutdown();
    if (g_gameHwnd && g_origWndProc) {
        SetWindowLongPtrW(g_gameHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_origWndProc));
    }
    if (g_in4Ctx) {
        {
            in4::ScopedImGuiContext scope(g_in4Ctx);
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplWin32_Shutdown();
        }
        ImGui::DestroyContext(g_in4Ctx);
        g_in4Ctx = nullptr;
    }
    g_origWndProc = nullptr;
    g_gameHwnd = nullptr;
    g_imguiReady = false;
}

bool CanSafelyOpenPanel() {
    return (g_catalogLoaded || g_ultLoaded || g_awLoaded || g_wmLoaded || g_xpLoaded) && g_imguiReady;
}

void SafeOpenPanel(in4::PanelId target) {
    if (!CanSafelyOpenPanel()) {
        ConPrint("[In4UI] Render context not ready yet; check in4_ui_boot.log.\n");
        return;
    }
    if (target == in4::PanelId::Buy && !g_catalogLoaded) target = in4::PanelId::Home;
    if (target == in4::PanelId::Ult && !g_ultLoaded) target = in4::PanelId::Home;
    if (target == in4::PanelId::Aw  && !g_awLoaded)  target = in4::PanelId::Home;
    if (target == in4::PanelId::Wm  && !g_wmLoaded)  target = in4::PanelId::Home;
    if (target == in4::PanelId::Xp  && !g_xpLoaded)  target = in4::PanelId::Home;
    g_state.activePanel = target;
    in4::SetPanelOpen(true);
}

void RenderOverlayFrame(HDC hdc) {
    if (!hdc || !(g_catalogLoaded || g_ultLoaded || g_awLoaded || g_wmLoaded || g_xpLoaded) || wglGetCurrentContext() == nullptr) return;
    HWND hwnd = WindowFromDC(hdc);
    if (!hwnd) return;

    EnsureImGuiInit(hwnd);
    if (!in4::IsPanelOpen()) return;

    ResolveGlProcsOnce();
    GLint prevFbo = 0;
    if (g_glBindFramebuffer) {
        glGetIntegerv(kGL_DRAW_FRAMEBUFFER_BINDING, &prevFbo);
        if (prevFbo != 0) g_glBindFramebuffer(kGL_DRAW_FRAMEBUFFER, 0);
    }

    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int fbW = rc.right - rc.left;
    const int fbH = rc.bottom - rc.top;

    unsigned int blurTexId = 0;
    if (in4::GetShdThemePrefs().blurEnabled && fbW > 8 && fbH > 8) {
        float px = 0.0f, py = 0.0f, pw = 0.0f, ph = 0.0f;
        in4::GetMainPanelRect(static_cast<float>(fbW), static_cast<float>(fbH), px, py, pw, ph);
        blurTexId = g_backdropBlur.CaptureAndBlur(static_cast<int>(px), static_cast<int>(py),
                                                  static_cast<int>(pw), static_cast<int>(ph),
                                                  fbW, fbH);
    }

    bool closeReq = false;
    {
        in4::ScopedImGuiContext scope(g_in4Ctx);
        ImGuiIO& io = ImGui::GetIO();
        io.MouseDrawCursor = true;
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplWin32_NewFrame();
        if (io.DisplaySize.x <= 1.0f || io.DisplaySize.y <= 1.0f) {
            io.DisplaySize = ImVec2(static_cast<float>(fbW), static_cast<float>(fbH));
        }
        {
            float px = 0.0f, py = 0.0f, pw = 0.0f, ph = 0.0f;
            in4::GetMainPanelRect(io.DisplaySize.x, io.DisplaySize.y, px, py, pw, ph);
            in4::SyncShdUiScale(pw, ph, g_bakedFontPx);
        }

        ImGui::NewFrame();
        if (g_state.activePanel == in4::PanelId::Buy && g_catalogLoaded) {
            if (in4::RenderBuyPanel(g_catalog, g_state, NowSec(), &EngineSendClientCmd, &closeReq, blurTexId)) {
                g_state.activePanel = in4::PanelId::Home;
            }
        } else if (g_state.activePanel == in4::PanelId::Ult && g_ultLoaded) {
            if (in4::RenderUltPanel(g_ultCatalog, g_state, NowSec(), &EngineSendClientCmd, &closeReq, blurTexId)) {
                g_state.activePanel = in4::PanelId::Home;
            }
        } else if (g_state.activePanel == in4::PanelId::Aw && g_awLoaded) {
            int jumpGun = -1;
            auto nav = in4::RenderAwPanel(g_awCatalog, g_state, NowSec(), &EngineSendClientCmd, &closeReq, blurTexId, &jumpGun);
            if (nav == in4::AwNavAction::BackToHome) {
                g_state.activePanel = in4::PanelId::Home;
            } else if (nav == in4::AwNavAction::OpenUlt && g_ultLoaded) {
                in4::SetUltSelectedGun(jumpGun);
                g_state.activePanel = in4::PanelId::Ult;
            }
        } else if (g_state.activePanel == in4::PanelId::Wm && g_wmLoaded) {
            if (in4::RenderWmPanel(g_wmCatalog, g_state, NowSec(), &EngineSendClientCmd, &closeReq, blurTexId)) {
                g_state.activePanel = in4::PanelId::Home;
            }
        } else if (g_state.activePanel == in4::PanelId::Xp && g_xpLoaded) {
            if (in4::RenderXpPanel(g_xpCatalog, g_state, NowSec(), &EngineSendClientCmd, &closeReq, blurTexId)) {
                g_state.activePanel = in4::PanelId::Home;
            }
        } else if (g_state.activePanel == in4::PanelId::Tools) {
            auto nav = in4::RenderToolsPanel(g_state, g_mapCatalog.maps.size(), NowSec(), &EngineSendClientCmd, &closeReq, blurTexId);
            if (nav == in4::ToolsNavAction::BackToHome) {
                g_state.activePanel = in4::PanelId::Home;
            } else if (nav == in4::ToolsNavAction::OpenMaps && g_mapsLoaded) {
                g_state.activePanel = in4::PanelId::Maps;
            } else if (nav == in4::ToolsNavAction::OpenFarm) {
                g_state.activePanel = in4::PanelId::Farm;
            }
        } else if (g_state.activePanel == in4::PanelId::Maps && g_mapsLoaded) {
            if (in4::RenderMapsPanel(g_mapCatalog, g_state, NowSec(), &EngineSendClientCmd, &closeReq, blurTexId)) {
                g_state.activePanel = in4::PanelId::Home;
            }
        } else if (g_state.activePanel == in4::PanelId::Farm) {
            if (in4::RenderFarmPanel(g_farmCatalog, g_wmCatalog, g_awCatalog, g_state, NowSec(), &EngineSendClientCmd, &closeReq, blurTexId)) {
                g_state.activePanel = in4::PanelId::Home;
            }
        } else {
            in4::RenderHomePanel(g_catalog, g_ultCatalog, g_state, NowSec(), &EngineSendClientCmd, &closeReq, blurTexId);
        }
        ImGui::Render();

        if (ImDrawData* dd = ImGui::GetDrawData()) {
            ImGui_ImplOpenGL3_RenderDrawData(dd);
        }
    }

    if (g_glBindFramebuffer && prevFbo != 0) {
        g_glBindFramebuffer(kGL_DRAW_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
    }

    if (closeReq) {
        in4::SetPanelOpen(false);
    }
}

// ==================== Hooks ====================

int __MsgFunc_TextMsg(const char* pszName, int iSize, void* pbuf) {
    if (pbuf && iSize >= 2) {
        const auto* bytes = static_cast<const uint8_t*>(pbuf);
        const int dest = bytes[0];
        if (dest == kHudPrintConsole) {
            const char* text = reinterpret_cast<const char*>(bytes + 1);
            const size_t maxLen = static_cast<size_t>(iSize - 1);
            const size_t len = strnlen(text, maxLen);
            std::string_view sv(text, len);

            if (in4::IsIn4WireMessage(sv)) {
                in4::HandleWireMessage(sv, g_catalog, g_ultCatalog, g_awCatalog, g_wmCatalog, g_xpCatalog, g_state, NowSec());
                if (g_state.openRequested) {
                    g_state.openRequested = false;
                    if (g_state.openTarget == in4::PanelId::Wm) {
                        in4::SetWmPanelTab(g_state.openWmTab);
                    }
                    SafeOpenPanel(g_state.openTarget);
                }
                if (g_state.closeRequested) {
                    g_state.closeRequested = false;
                    in4::SetPanelOpen(false);
                }
                return 1;
            }
        }
    }
    return g_origTextMsg ? g_origTextMsg(pszName, iSize, pbuf) : 0;
}

BOOL WINAPI Hooked_GdiSwapBuffers(HDC hdc) {
    g_gdiSwapSeen = true;
    RenderOverlayFrame(hdc);
    return g_origGdiSwap ? g_origGdiSwap(hdc) : FALSE;
}

BOOL WINAPI Hooked_WglSwapBuffers(HDC hdc) {
    g_wglSwapSeen = true;
    if (!g_gdiSwapSeen) {
        RenderOverlayFrame(hdc);
    }
    return g_origWglSwap ? g_origWglSwap(hdc) : FALSE;
}

void HookTextMsgIfReady() {
    if (g_userMsgHooked || !g_pMetaHookAPI || !g_pMetaHookAPI->HookUserMsg) return;
    pfnUserMsgHook orig = g_pMetaHookAPI->HookUserMsg("TextMsg", &__MsgFunc_TextMsg);
    if (orig) {
        g_origTextMsg = orig;
        g_userMsgHooked = true;
    }
}

void HookSwapBuffersIfReady() {
    if (!g_pMetaHookAPI || !g_pMetaHookAPI->InlineHook) return;
    if (!g_gdiSwapHook) {
        if (HMODULE hGdi = GetModuleHandleA("gdi32.dll")) {
            if (void* pfn = reinterpret_cast<void*>(GetProcAddress(hGdi, "SwapBuffers"))) {
                g_gdiSwapHook = g_pMetaHookAPI->InlineHook(pfn, reinterpret_cast<void*>(&Hooked_GdiSwapBuffers),
                                                           reinterpret_cast<void**>(&g_origGdiSwap));
            }
        }
    }
    if (!g_wglSwapHook) {
        if (HMODULE hGL = GetModuleHandleA("opengl32.dll")) {
            if (void* pfn = reinterpret_cast<void*>(GetProcAddress(hGL, "wglSwapBuffers"))) {
                g_wglSwapHook = g_pMetaHookAPI->InlineHook(pfn, reinterpret_cast<void*>(&Hooked_WglSwapBuffers),
                                                           reinterpret_cast<void**>(&g_origWglSwap));
            }
        }
    }
}

void Cmd_Toggle(void) {
    if (in4::IsPanelOpen()) in4::SetPanelOpen(false);
    else SafeOpenPanel(in4::PanelId::Home);
}

void Cmd_Hello(void) {
    const std::string cmd = in4::EncodeHelloCmd(true);
    EngineSendClientCmd(cmd.c_str());
}

void Cmd_Status(void) {
    if (!gEngfuncs.Con_Printf) return;
    gEngfuncs.Con_Printf(
        "[In4UI] v2.8 | shop=%d(%u) ult=%d(%u) aw=%d(%u) wm=%d(%u) xp=%d(%u) maps=%d(%u) farm=%d | imgui=%d | conn=%d caps=%d%d%d%d%d admin=%d adm=%d(s=%d,wm=%d,aw=%d) | key=%s blur=%d alpha=%.2f\n",
        g_catalogLoaded ? 1 : 0, static_cast<unsigned>(g_catalog.items.size()),
        g_ultLoaded ? 1 : 0, static_cast<unsigned>(g_ultCatalog.guns.size()),
        g_awLoaded ? 1 : 0, static_cast<unsigned>(g_awCatalog.guns.size()),
        g_wmLoaded ? 1 : 0, static_cast<unsigned>(g_wmCatalog.skills.size()),
        g_xpLoaded ? 1 : 0, static_cast<unsigned>(g_xpCatalog.skills.size()),
        g_mapsLoaded ? 1 : 0, static_cast<unsigned>(g_mapCatalog.maps.size()),
        g_farmLoaded ? 1 : 0,
        g_imguiReady ? 1 : 0,
        g_state.connected ? 1 : 0,
        g_state.hasBuyCap ? 1 : 0,
        g_state.hasUltCap ? 1 : 0,
        g_state.hasAwCap ? 1 : 0,
        g_state.hasWmCap ? 1 : 0,
        g_state.hasXpCap ? 1 : 0,
        g_state.IsAdmin() ? 1 : 0,
        g_state.farm.target.valid ? 1 : 0,
        g_state.farm.target.slot,
        g_state.farm.target.hasWm ? 1 : 0,
        g_state.farm.target.hasAw ? 1 : 0,
        g_uiConfig.hotkey.c_str(),
        in4::GetShdThemePrefs().blurEnabled ? 1 : 0,
        in4::GetShdThemePrefs().glassAlpha);
}

// ==================== Client Export Hooks ====================

void HUD_Init(void) {
    BootLog("HUD_Init: v2.6 enter");
    if (gExportfuncs.HUD_Init) gExportfuncs.HUD_Init();

    EnsureDllDir();
    if (!g_configPath.empty() && in4::LoadUiConfig(g_configPath, g_uiConfig)) {
        in4::GetShdThemePrefs().blurEnabled = g_uiConfig.blurEnabled;
        in4::GetShdThemePrefs().glassAlpha  = g_uiConfig.glassAlpha;
        BootLog("HUD_Init: loaded in4_ui.cfg");
    }

    LoadCatalogsNextToDll();
    BootLog(g_catalogLoaded ? "HUD_Init: shop_v1.json OK" : "HUD_Init: shop_v1.json MISSING");
    BootLog(g_ultLoaded ? "HUD_Init: ult_v1.json OK" : "HUD_Init: ult_v1.json MISSING");
    BootLog(g_awLoaded ? "HUD_Init: aw_v1.json OK" : "HUD_Init: aw_v1.json MISSING");
    BootLog(g_wmLoaded ? "HUD_Init: wm_v1.json OK" : "HUD_Init: wm_v1.json MISSING");
    BootLog(g_xpLoaded ? "HUD_Init: xp_v1.json OK" : "HUD_Init: xp_v1.json MISSING");
    BootLog(g_mapsLoaded ? "HUD_Init: maps_v1.json OK" : "HUD_Init: maps_v1.json MISSING");
    BootLog(g_farmLoaded ? "HUD_Init: farm_v1.json OK" : "HUD_Init: farm_v1.json MISSING");

    if (gEngfuncs.pfnRegisterVariable) {
        g_cvHotkey = gEngfuncs.pfnRegisterVariable("in4_ui_key", g_uiConfig.hotkey.c_str(), FCVAR_CLIENTDLL | FCVAR_ARCHIVE);
        ApplyHotkeyString(g_uiConfig.hotkey);
    }
    if (gEngfuncs.pfnAddCommand) {
        gEngfuncs.pfnAddCommand("in4_ui_toggle", &Cmd_Toggle);
        gEngfuncs.pfnAddCommand("in4_ui_hello",  &Cmd_Hello);
        gEngfuncs.pfnAddCommand("in4_ui_status", &Cmd_Status);
    }

    HookTextMsgIfReady();
    HookSwapBuffersIfReady();
    BootLog("HUD_Init: v2.6 exit");
}

int HUD_VidInit(void) {
    in4::SetPanelOpen(false);
    g_state.farm.target = in4::FarmSnapshot::AdminTargetSnapshot{};
    in4::ResetFarmUiSession();
    RefreshHotkeyFromCvar();
    int ret = gExportfuncs.HUD_VidInit ? gExportfuncs.HUD_VidInit() : 1;
    HookTextMsgIfReady();
    HookSwapBuffersIfReady();
    return ret;
}

int HUD_Redraw(float time, int intermission) {
    int ret = gExportfuncs.HUD_Redraw ? gExportfuncs.HUD_Redraw(time, intermission) : 1;
    g_hudRedrawSeen = true;
    if (!g_gdiSwapSeen && !g_wglSwapSeen && ++g_hudRedrawSkip >= 30) {
        RenderOverlayFrame(wglGetCurrentDC());
    }
    return ret;
}

void HUD_Reset(void) {
    in4::SetPanelOpen(false);
    if (gExportfuncs.HUD_Reset) gExportfuncs.HUD_Reset();
}

void HUD_Shutdown(void) {
    SaveConfigIfDirty();
    in4::SetPanelOpen(false);
    in4::ResetFarmUiSession();
    g_state.ResetSession();
    if (gExportfuncs.HUD_Shutdown) gExportfuncs.HUD_Shutdown();
}

int HUD_Key_Event(int down, int keynum, const char* pszCurrentBinding) {
    if (in4::IsPanelOpen()) {
        if (down && keynum == kKeyEscape) {
            in4::SetPanelOpen(false);
        }
        return 0;
    }
    if (down && keynum == g_toggleHlKey && (!gEngfuncs.Con_IsVisible || !gEngfuncs.Con_IsVisible())) {
        RefreshHotkeyFromCvar();
        if (CanSafelyOpenPanel()) {
            SafeOpenPanel(in4::PanelId::Home);
            return 0;
        }
    }
    return gExportfuncs.HUD_Key_Event ? gExportfuncs.HUD_Key_Event(down, keynum, pszCurrentBinding) : 1;
}

} // namespace

// ==================== MetaHookSv IPluginsV4 Implementation ====================

void IPluginsV4::Init(metahook_api_t* pAPI, mh_interface_t* pInterface, mh_enginesave_t* pSave) {
    g_pMetaHookAPI = pAPI;
    g_pInterface   = pInterface;
    g_pMetaSave    = pSave;
    ResetBootLog();
    char buf[160];
    std::snprintf(buf, sizeof(buf), "Init v2.0: mhApiVer=%d engType=%d build=%lu",
                  pInterface ? pInterface->MetaHookAPIVersion : -1,
                  (pAPI && pAPI->GetEngineType) ? pAPI->GetEngineType() : -1,
                  (pAPI && pAPI->GetEngineBuildnum) ? static_cast<unsigned long>(pAPI->GetEngineBuildnum()) : 0UL);
    BootLog(buf);
}

void IPluginsV4::Shutdown(void) {
    SaveConfigIfDirty();
    in4::SetPanelOpen(false);
    g_state.ResetSession();
    if (g_gdiSwapHook && g_pMetaHookAPI && g_pMetaHookAPI->UnHook) {
        g_pMetaHookAPI->UnHook(g_gdiSwapHook);
        g_gdiSwapHook = nullptr;
    }
    if (g_wglSwapHook && g_pMetaHookAPI && g_pMetaHookAPI->UnHook) {
        g_pMetaHookAPI->UnHook(g_wglSwapHook);
        g_wglSwapHook = nullptr;
    }
    ShutdownImGui();
}

void IPluginsV4::LoadEngine(cl_enginefunc_t* pEngfuncs) {
    if (pEngfuncs) std::memcpy(&gEngfuncs, pEngfuncs, sizeof(gEngfuncs));
}

void IPluginsV4::LoadClient(cl_exportfuncs_t* pExportFuncs) {
    if (!pExportFuncs) return;
    std::memcpy(&gExportfuncs, pExportFuncs, sizeof(gExportfuncs));
    pExportFuncs->HUD_Init      = &HUD_Init;
    pExportFuncs->HUD_VidInit   = &HUD_VidInit;
    pExportFuncs->HUD_Redraw    = &HUD_Redraw;
    pExportFuncs->HUD_Reset     = &HUD_Reset;
    pExportFuncs->HUD_Shutdown  = &HUD_Shutdown;
    pExportFuncs->HUD_Key_Event = &HUD_Key_Event;
}

void IPluginsV4::ExitGame(int) {
    IPluginsV4::Shutdown();
}

const char* IPluginsV4::GetVersion(void) {
    return "In4UI v2.0.1 (phase2: Home + !buy + !ult)";
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);

BOOL WINAPI DllMain(HINSTANCE hInst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_selfModule = hInst;
        DisableThreadLibraryCalls(hInst);
    }
    return TRUE;
}
