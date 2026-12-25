// plugin_main.cpp — MetaHookSv IPluginsV4 Client Plugin for In4 UI (Phase 1: !buy)
// Completely isolated from ProjectSvenDivision:
//   - Independent protocol prefix: \x01IN4| (passes \x01SDIV| and all other TextMsg straight through)
//   - Independent handshake cmd:   .in4_hello 1
//   - Independent ImGuiContext*    (statically compiled Dear ImGui, IniFilename = nullptr)
//   - Default hotkey:              O (0x4F), configurable via cvar `in4_ui_key` (never steals Home)
//   - Render backend:              Dear ImGui OpenGL3 (GLSL shader + own VAO/VBO, safe with Renderer.dll)
//   - Render hooks:                gdi32!SwapBuffers primary + opengl32!wglSwapBuffers fallback + HUD_Redraw fallback
//   - Ref-count-safe cursor release/capture on open/close edge ONLY; NEVER corrupts ShowCursor count!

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
#include "in4_input.h"
#include "in4_net.h"
#include "in4_state.h"
#include "shd_blur.h"
#include "ui_buy.h"

// Required globals declared extern in metahook.h
mh_interface_t*  g_pInterface   = nullptr;
cl_enginefunc_t  gEngfuncs      = {};
metahook_api_t*  g_pMetaHookAPI = nullptr;
mh_enginesave_t* g_pMetaSave    = nullptr;
cl_exportfuncs_t gExportfuncs   = {};

namespace {

constexpr int    kHudPrintConsole             = 2;
constexpr int    kKeyEscape                   = 27;
constexpr int    kKeyF1                       = 135; // GoldSrc K_F1..K_F12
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
in4::AppState         g_state;
in4::ShdBackdropBlur  g_backdropBlur;
ImGuiContext*         g_in4Ctx           = nullptr;
HWND             g_gameHwnd         = nullptr;
WNDPROC          g_origWndProc      = nullptr;
bool             g_imguiReady       = false;
bool             g_catalogLoaded    = false;
bool             g_userMsgHooked    = false;
bool             g_gdiSwapSeen      = false;
bool             g_wglSwapSeen      = false;
bool             g_hudRedrawSeen    = false;
bool             g_loggedRenderPath = false;
bool             g_loggedOpenFrame  = false;
bool             g_loggedWireHello  = false;
bool             g_loggedWireBuy    = false;
int              g_textMsgLogCount  = 0;
int              g_txLogCount       = 0;
int              g_hudRedrawSkip    = 0;
int              g_toggleHlKey      = 'o';
std::string      g_catalogPathUsed;
std::string      g_bootLogPath;

double NowSec() {
    using clock = std::chrono::steady_clock;
    static const auto t0 = clock::now();
    return std::chrono::duration<double>(clock::now() - t0).count();
}

void InitBootLogPath() {
    if (!g_bootLogPath.empty() || !g_selfModule) return;
    char dllPath[MAX_PATH] = {};
    if (GetModuleFileNameA(g_selfModule, dllPath, MAX_PATH) > 0) {
        std::string dir(dllPath);
        size_t slash = dir.find_last_of("\\/");
        if (slash != std::string::npos) dir.resize(slash + 1);
        g_bootLogPath = dir + "in4_ui_boot.log";
    }
}

void BootLog(const char* msg) {
    InitBootLogPath();
    if (g_bootLogPath.empty() || !msg) return;
    FILE* f = std::fopen(g_bootLogPath.c_str(), "ab");
    if (!f) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    std::fprintf(f, "[%02u:%02u:%02u.%03u] %s\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
    std::fclose(f);
}

void ResetBootLog() {
    InitBootLogPath();
    if (g_bootLogPath.empty()) return;
    FILE* f = std::fopen(g_bootLogPath.c_str(), "wb");
    if (f) std::fclose(f);
}

void ConPrint(const char* msg) {
    if (gEngfuncs.Con_Printf && msg) {
        gEngfuncs.Con_Printf("%s", msg);
    }
}

void ResolveSdlProcsOnce() {
    if (g_sdlChecked) return;
    g_sdlChecked = true;
    HMODULE hSdl = GetModuleHandleA("SDL2.dll");
    if (!hSdl) return;
    g_sdlSetRelMouse = reinterpret_cast<SdlSetRelMouseFn>(GetProcAddress(hSdl, "SDL_SetRelativeMouseMode"));
    g_sdlGetRelMouse = reinterpret_cast<SdlGetRelMouseFn>(GetProcAddress(hSdl, "SDL_GetRelativeMouseMode"));
    BootLog(g_sdlSetRelMouse ? "SDL2 relative mouse API found" : "SDL2 loaded without relative mouse API");
}

void ResolveGlProcsOnce() {
    if (g_glProcsLoaded) return;
    g_glProcsLoaded = true;
    g_glBindFramebuffer = reinterpret_cast<GlBindFramebufferFn>(wglGetProcAddress("glBindFramebuffer"));
}

void EngineSendClientCmd(const char* cmd) {
    if (!cmd || !cmd[0] || !gEngfuncs.pfnClientCmd) return;
    if (g_txLogCount < 10) {
        ++g_txLogCount;
        char logBuf[160];
        std::snprintf(logBuf, sizeof(logBuf), "Wire TX: %s", cmd);
        BootLog(logBuf);
    }
    char buf[192];
    std::snprintf(buf, sizeof(buf), "%s\n", cmd);
    gEngfuncs.pfnClientCmd(buf);
}

void EngineReleaseMouseOnce() {
    ResolveSdlProcsOnce();
    if (g_sdlGetRelMouse && g_sdlSetRelMouse) {
        g_savedRelMouse = (g_sdlGetRelMouse() != 0);
        if (g_savedRelMouse) {
            g_sdlSetRelMouse(0);
        }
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
    BootLog("Panel opened: mouse released");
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
    BootLog("Panel closed: mouse restored");
}

void OnPanelOpenEdge() {
    if (g_state.connected) {
        const std::string cmd = in4::EncodeSyncCmd("buy");
        EngineSendClientCmd(cmd.c_str());
    } else {
        const std::string hello = in4::EncodeHelloCmd(true);
        EngineSendClientCmd(hello.c_str());
    }
}

void RefreshHotkeyFromCvar() {
    uint32_t vk = in4::kDefaultHotkey;
    int hlKey = 'o';

    if (g_cvHotkey && g_cvHotkey->string && g_cvHotkey->string[0]) {
        std::string k(g_cvHotkey->string);
        std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        if (k == "HOME") {
            ConPrint("[In4UI] Hotkey HOME is reserved; keeping O.\n");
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
    }

    g_toggleHlKey = hlKey;
    in4::SetToggleVk(vk);
}

void LoadCatalogNextToDll() {
    char dllPath[MAX_PATH] = {};
    if (g_selfModule && GetModuleFileNameA(g_selfModule, dllPath, MAX_PATH) > 0) {
        std::string dir(dllPath);
        size_t slash = dir.find_last_of("\\/");
        if (slash != std::string::npos) dir.resize(slash + 1);

        const std::string candidates[] = {
            dir + "shop_v1.json",
            dir + "catalog\\shop_v1.json",
            dir + "in4_ui\\shop_v1.json",
            dir + "in4_ui\\catalog\\shop_v1.json",
        };
        for (const auto& path : candidates) {
            std::string err;
            if (in4::LoadShopCatalogFromFile(path, g_catalog, err)) {
                g_catalogLoaded = true;
                g_catalogPathUsed = path;
                return;
            }
        }
    }
    g_catalogLoaded = false;
    g_catalogPathUsed.clear();
}

void LoadCjkFontLocked() {
    ImGuiIO& io = ImGui::GetIO();
    const char* candidates[] = {
        "C:\\Windows\\Fonts\\msyh.ttc",
        "C:\\Windows\\Fonts\\simhei.ttf",
        "C:\\Windows\\Fonts\\arialuni.ttf",
    };

    // Build compact custom glyph set: SimplifiedCommon + EVERY character in shop_v1.json + UI strings.
    // Fixes missing '?' glyphs (骰/洛/霰/狙/弩 etc.) while keeping the atlas tiny and crisp!
    static ImVector<ImWchar> s_customRanges;
    s_customRanges.clear();
    ImFontGlyphRangesBuilder builder;
    builder.AddRanges(io.Fonts->GetGlyphRangesChineseSimplifiedCommon());

    for (const auto& c : g_catalog.categories) {
        builder.AddText(c.name.c_str());
    }
    for (const auto& it : g_catalog.items) {
        builder.AddText(it.name.c_str());
        builder.AddText(it.ammo.c_str());
        builder.AddText(it.tag.c_str());
    }
    builder.AddText(
        "黑山军火终端等待握手图鉴版本不匹配请回退桥接已连接赏金折关闭"
        "当前处于阵亡状态复活后方可购买装备可正常浏览筛选"
        "高火力神装核心套装含满弹血甲全图鉴满配全部武器一键重买暂无购买记录"
        "幸运骰子免费冷却主战枪械重火力特殊补给装备搜索标签"
        "格洛克手枪左轮沙漠之鹰冲锋枪双持霰弹枪突击步枪榴弹连发狙击枪爆炸十字弩"
        "轻机枪转轮加特林火箭筒高斯粒子炮胶子光束炮蜂巢枪电击步枪孢子发射器传送蛇鲨虫群"
        "医疗包瞬间护甲适配觉醒上限长跳模块藤壶钩爪手雷炸弹绊雷撬棍管钳近战"
        "热键经典开关客户端仅发送指令全部扣款与发枪由服务端校验"
        "购买成功金币不足未取得有效暂时无法消费无效的商品编号操作过快稍后再试"
        "已触发未知返回状态毛玻璃透明度开关"
    );
    builder.BuildRanges(&s_customRanges);

    for (const char* path : candidates) {
        DWORD attr = GetFileAttributesA(path);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            if (io.Fonts->AddFontFromFileTTF(path, 16.0f, nullptr, s_customRanges.Data)) {
                BootLog("Loaded CJK font (SimplifiedCommon + catalog glyphs) OK");
                return;
            }
        }
    }
    io.Fonts->AddFontDefault();
    BootLog("Fallback to default ImGui font");
}

void EnsureImGuiInit(HWND hwnd) {
    if (g_imguiReady || !hwnd) return;
    g_gameHwnd = hwnd;

    const char* glVer = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const char* glRen = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    {
        char info[256];
        std::snprintf(info, sizeof(info), "GL: ver='%s' renderer='%s'", glVer ? glVer : "NULL", glRen ? glRen : "NULL");
        BootLog(info);
    }

    BootLog("EnsureImGuiInit: creating isolated ImGuiContext (OpenGL3 backend)");
    g_in4Ctx = ImGui::CreateContext(nullptr);
    bool gl3Ok = false;
    {
        in4::ScopedImGuiContext scope(g_in4Ctx);
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr; // zero config collision with ProjectSvenDivision
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        in4::ApplySdivTacticalTheme();
        LoadCjkFontLocked();
        ImGui_ImplWin32_Init(hwnd);
        // Auto-select #version 130 (desktop OpenGL 3.0+) compatible with both GL 3.x/4.x compat and core
        gl3Ok = ImGui_ImplOpenGL3_Init(nullptr);
    }

    {
        char b[96];
        std::snprintf(b, sizeof(b), "ImGui_ImplOpenGL3_Init: %s", gl3Ok ? "OK" : "FAILED");
        BootLog(b);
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
    RefreshHotkeyFromCvar();
    g_imguiReady = true;
    BootLog("EnsureImGuiInit: READY");
}

void ShutdownImGui() {
    if (!g_imguiReady) return;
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
    return g_catalogLoaded && g_imguiReady;
}

void SafeSetPanelOpen(bool open) {
    if (open && !CanSafelyOpenPanel()) {
        ConPrint("[In4UI] Render context not ready yet; refusing to lock input. Check in4_ui_boot.log.\n");
        BootLog("SafeSetPanelOpen(true) blocked: render context not ready");
        return;
    }
    in4::SetPanelOpen(open);
}

void RenderOverlayFrame(HDC hdc, const char* sourceTag) {
    if (!hdc || !g_catalogLoaded || wglGetCurrentContext() == nullptr) return;
    HWND hwnd = WindowFromDC(hdc);
    if (!hwnd) return;

    if (!g_loggedRenderPath) {
        g_loggedRenderPath = true;
        char b[160];
        std::snprintf(b, sizeof(b), "First render frame via %s (hwnd=%p)", sourceTag, static_cast<void*>(hwnd));
        BootLog(b);
    }

    EnsureImGuiInit(hwnd);
    if (!in4::IsPanelOpen()) return;

    ResolveGlProcsOnce();
    GLint prevFbo = 0;
    if (g_glBindFramebuffer) {
        glGetIntegerv(kGL_DRAW_FRAMEBUFFER_BINDING, &prevFbo);
        if (prevFbo != 0) g_glBindFramebuffer(kGL_DRAW_FRAMEBUFFER, 0);
    }

    // Clear stale GL errors before diagnosing our first open frame
    if (!g_loggedOpenFrame) {
        while (glGetError() != GL_NO_ERROR) {}
    }

    bool closeReq = false;
    int vtxCount = 0;
    int cmdLists = 0;
    int atlasW = 0, atlasH = 0;
    unsigned long long fontTexId = 0;
    float dispW = 0.0f, dispH = 0.0f;
    GLenum glErrNewFrame = 0;
    GLenum glErrRender = 0;

    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int fbW = rc.right - rc.left;
    const int fbH = rc.bottom - rc.top;

    // Capture & blur the backbuffer behind our !buy window (ONLY when open & blur enabled)
    unsigned int blurTexId = 0;
    if (in4::GetShdThemePrefs().blurEnabled && fbW > 8 && fbH > 8) {
        float px = 0.0f, py = 0.0f, pw = 0.0f, ph = 0.0f;
        in4::GetBuyPanelRect(static_cast<float>(fbW), static_cast<float>(fbH), px, py, pw, ph);
        blurTexId = g_backdropBlur.CaptureAndBlur(static_cast<int>(px), static_cast<int>(py),
                                                  static_cast<int>(pw), static_cast<int>(ph),
                                                  fbW, fbH);
    }

    {
        in4::ScopedImGuiContext scope(g_in4Ctx);
        ImGuiIO& io = ImGui::GetIO();
        io.MouseDrawCursor = true;
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplWin32_NewFrame();
        if (!g_loggedOpenFrame) glErrNewFrame = glGetError();

        if (io.DisplaySize.x <= 1.0f || io.DisplaySize.y <= 1.0f) {
            io.DisplaySize = ImVec2(static_cast<float>(fbW), static_cast<float>(fbH));
        }
        dispW = io.DisplaySize.x;
        dispH = io.DisplaySize.y;
        atlasW = io.Fonts->TexWidth;
        atlasH = io.Fonts->TexHeight;
        fontTexId = static_cast<unsigned long long>(io.Fonts->TexID);

        ImGui::NewFrame();
        in4::RenderBuyPanel(g_catalog, g_state, NowSec(), &EngineSendClientCmd, &closeReq, blurTexId);
        ImGui::Render();

        ImDrawData* dd = ImGui::GetDrawData();
        if (dd) {
            vtxCount = dd->TotalVtxCount;
            cmdLists = dd->CmdListsCount;
            ImGui_ImplOpenGL3_RenderDrawData(dd);
        }
        if (!g_loggedOpenFrame) glErrRender = glGetError();
    }

    if (g_glBindFramebuffer && prevFbo != 0) {
        g_glBindFramebuffer(kGL_DRAW_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
    }

    if (!g_loggedOpenFrame) {
        g_loggedOpenFrame = true;
        char b[256];
        std::snprintf(b, sizeof(b),
            "OpenFrameGL3[%s]: disp=%.0fx%.0f vtx=%d lists=%d atlas=%dx%d tex=%llu "
            "prevFbo=%d errNF=0x%X errRD=0x%X conn=%d buy=%d",
            sourceTag, dispW, dispH, vtxCount, cmdLists, atlasW, atlasH, fontTexId,
            prevFbo, static_cast<unsigned>(glErrNewFrame), static_cast<unsigned>(glErrRender),
            g_state.connected ? 1 : 0, g_state.buy.valid ? 1 : 0);
        BootLog(b);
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
        const char* text = reinterpret_cast<const char*>(bytes + 1);
        const size_t maxLen = static_cast<size_t>(iSize - 1);
        const size_t len = strnlen(text, maxLen);
        std::string_view sv(text, len);

        // Log any message mentioning IN4 (regardless of dest) or the first 5 TextMsg packets for diagnostics
        const bool mentionsIn4 = (sv.find("IN4") != std::string_view::npos);
        if (mentionsIn4 || g_textMsgLogCount < 5) {
            if (!mentionsIn4) ++g_textMsgLogCount;
            char hexBuf[64] = {};
            size_t dumpN = (len < 12) ? len : 12;
            char* p = hexBuf;
            for (size_t i = 0; i < dumpN; ++i) {
                p += std::snprintf(p, 4, "%02X ", static_cast<unsigned>(bytes[1 + i]));
            }
            char line[200];
            std::snprintf(line, sizeof(line), "TextMsgRX dest=%d len=%u hex=[%s] txt='%.40s'",
                          dest, static_cast<unsigned>(len), hexBuf, text);
            BootLog(line);
        }

        if (dest == kHudPrintConsole && in4::IsIn4WireMessage(sv)) {
            in4::HandleWireMessage(sv, g_catalog, g_state, NowSec());
            if (g_state.connected && !g_loggedWireHello) {
                g_loggedWireHello = true;
                BootLog("Wire RX: HELLO received");
            }
            if (g_state.buy.valid && !g_loggedWireBuy) {
                g_loggedWireBuy = true;
                char b[96];
                std::snprintf(b, sizeof(b), "Wire RX: BUY money=%d flags=%u ap=%d",
                              g_state.buy.money, g_state.buy.flags, g_state.buy.maxAp);
                BootLog(b);
            }
            if (g_state.openRequested) {
                g_state.openRequested = false;
                BootLog("Wire RX: OPEN|buy");
                SafeSetPanelOpen(true);
            }
            if (g_state.closeRequested) {
                g_state.closeRequested = false;
                BootLog("Wire RX: CLOSE");
                in4::SetPanelOpen(false);
            }
            return 1; // consumed: do not print raw \x01IN4| line to console
        }
    }
    return g_origTextMsg ? g_origTextMsg(pszName, iSize, pbuf) : 0;
}

BOOL WINAPI Hooked_GdiSwapBuffers(HDC hdc) {
    g_gdiSwapSeen = true;
    RenderOverlayFrame(hdc, "gdi32!SwapBuffers");
    return g_origGdiSwap ? g_origGdiSwap(hdc) : FALSE;
}

BOOL WINAPI Hooked_WglSwapBuffers(HDC hdc) {
    g_wglSwapSeen = true;
    if (!g_gdiSwapSeen) {
        RenderOverlayFrame(hdc, "opengl32!wglSwapBuffers");
    }
    return g_origWglSwap ? g_origWglSwap(hdc) : FALSE;
}

void HookTextMsgIfReady() {
    if (g_userMsgHooked || !g_pMetaHookAPI || !g_pMetaHookAPI->HookUserMsg) return;
    BootLog("HookTextMsgIfReady: calling HookUserMsg(TextMsg)");
    pfnUserMsgHook orig = g_pMetaHookAPI->HookUserMsg("TextMsg", &__MsgFunc_TextMsg);
    if (orig) {
        g_origTextMsg = orig;
        g_userMsgHooked = true;
        BootLog("HookTextMsgIfReady: OK");
    } else {
        BootLog("HookTextMsgIfReady: returned NULL (will retry in VidInit)");
    }
}

void HookSwapBuffersIfReady() {
    if (!g_pMetaHookAPI || !g_pMetaHookAPI->InlineHook) return;

    if (!g_gdiSwapHook) {
        HMODULE hGdi = GetModuleHandleA("gdi32.dll");
        if (hGdi) {
            void* pfn = reinterpret_cast<void*>(GetProcAddress(hGdi, "SwapBuffers"));
            if (pfn) {
                BootLog("HookSwapBuffers: InlineHook(gdi32!SwapBuffers)");
                g_gdiSwapHook = g_pMetaHookAPI->InlineHook(pfn, reinterpret_cast<void*>(&Hooked_GdiSwapBuffers),
                                                           reinterpret_cast<void**>(&g_origGdiSwap));
                BootLog(g_gdiSwapHook ? "HookSwapBuffers: gdi32 OK" : "HookSwapBuffers: gdi32 failed");
            }
        }
    }

    if (!g_wglSwapHook) {
        HMODULE hGL = GetModuleHandleA("opengl32.dll");
        if (hGL) {
            void* pfn = reinterpret_cast<void*>(GetProcAddress(hGL, "wglSwapBuffers"));
            if (pfn) {
                BootLog("HookSwapBuffers: InlineHook(opengl32!wglSwapBuffers)");
                g_wglSwapHook = g_pMetaHookAPI->InlineHook(pfn, reinterpret_cast<void*>(&Hooked_WglSwapBuffers),
                                                           reinterpret_cast<void**>(&g_origWglSwap));
                BootLog(g_wglSwapHook ? "HookSwapBuffers: opengl32 OK" : "HookSwapBuffers: opengl32 failed");
            }
        }
    }
}

void Cmd_Toggle(void) {
    if (!g_catalogLoaded) {
        LoadCatalogNextToDll();
        if (!g_catalogLoaded) {
            ConPrint("[In4UI] shop_v1.json not found next to In4Ui.dll!\n");
            return;
        }
    }
    SafeSetPanelOpen(!in4::IsPanelOpen());
}

void Cmd_Hello(void) {
    const std::string cmd = in4::EncodeHelloCmd(true);
    EngineSendClientCmd(cmd.c_str());
}

void Cmd_Status(void) {
    if (!gEngfuncs.Con_Printf) return;
    gEngfuncs.Con_Printf(
        "[In4UI] v1.3 GL3 | catalog=%s (%u) | imgui=%d | gdi=%d wgl=%d hud=%d | conn=%d buy=%d mis=%d open=%d key=%s\n",
        g_catalogLoaded ? g_catalogPathUsed.c_str() : "MISSING",
        static_cast<unsigned>(g_catalog.items.size()),
        g_imguiReady ? 1 : 0,
        g_gdiSwapSeen ? 1 : 0,
        g_wglSwapSeen ? 1 : 0,
        g_hudRedrawSeen ? 1 : 0,
        g_state.connected ? 1 : 0,
        g_state.hasBuyCap ? 1 : 0,
        g_state.shopVerMismatch ? 1 : 0,
        in4::IsPanelOpen() ? 1 : 0,
        (g_cvHotkey && g_cvHotkey->string) ? g_cvHotkey->string : "O");
}

// ==================== Client Export Hooks ====================

void HUD_Init(void) {
    BootLog("HUD_Init: enter");
    if (gExportfuncs.HUD_Init) gExportfuncs.HUD_Init();
    BootLog("HUD_Init: after orig HUD_Init");

    LoadCatalogNextToDll();
    BootLog(g_catalogLoaded ? "HUD_Init: catalog loaded OK" : "HUD_Init: catalog MISSING");

    if (gEngfuncs.pfnRegisterVariable) {
        g_cvHotkey = gEngfuncs.pfnRegisterVariable("in4_ui_key", "O", FCVAR_CLIENTDLL | FCVAR_ARCHIVE);
        RefreshHotkeyFromCvar();
        BootLog("HUD_Init: cvar registered");
    }
    if (gEngfuncs.pfnAddCommand) {
        gEngfuncs.pfnAddCommand("in4_ui_toggle", &Cmd_Toggle);
        gEngfuncs.pfnAddCommand("in4_ui_hello",  &Cmd_Hello);
        gEngfuncs.pfnAddCommand("in4_ui_status", &Cmd_Status);
        BootLog("HUD_Init: commands registered");
    }

    HookTextMsgIfReady();
    HookSwapBuffersIfReady();
    BootLog("HUD_Init: exit");
}

int HUD_VidInit(void) {
    BootLog("HUD_VidInit: enter");
    in4::SetPanelOpen(false);
    // Do NOT wipe g_state here: Sven Co-op often fires a second HUD_VidInit right after
    // In4Bridge's RestorePrefDelayed sends HELLO|1|1|buy on connect.
    RefreshHotkeyFromCvar();
    int ret = gExportfuncs.HUD_VidInit ? gExportfuncs.HUD_VidInit() : 1;
    HookTextMsgIfReady();
    HookSwapBuffersIfReady();
    BootLog("HUD_VidInit: exit");
    return ret;
}

int HUD_Redraw(float time, int intermission) {
    int ret = gExportfuncs.HUD_Redraw ? gExportfuncs.HUD_Redraw(time, intermission) : 1;
    g_hudRedrawSeen = true;
    if (!g_gdiSwapSeen && !g_wglSwapSeen) {
        if (++g_hudRedrawSkip >= 30) {
            RenderOverlayFrame(wglGetCurrentDC(), "HUD_Redraw fallback");
        }
    }
    return ret;
}

void HUD_Reset(void) {
    in4::SetPanelOpen(false);
    if (gExportfuncs.HUD_Reset) gExportfuncs.HUD_Reset();
}

void HUD_Shutdown(void) {
    in4::SetPanelOpen(false);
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
            SafeSetPanelOpen(true);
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
    std::snprintf(buf, sizeof(buf), "Init: mhApiVer=%d engType=%d build=%lu",
                  pInterface ? pInterface->MetaHookAPIVersion : -1,
                  (pAPI && pAPI->GetEngineType) ? pAPI->GetEngineType() : -1,
                  (pAPI && pAPI->GetEngineBuildnum) ? static_cast<unsigned long>(pAPI->GetEngineBuildnum()) : 0UL);
    BootLog(buf);
}

void IPluginsV4::Shutdown(void) {
    BootLog("Shutdown: enter");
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
    BootLog("Shutdown: exit");
}

void IPluginsV4::LoadEngine(cl_enginefunc_t* pEngfuncs) {
    BootLog("LoadEngine: enter");
    if (pEngfuncs) {
        std::memcpy(&gEngfuncs, pEngfuncs, sizeof(gEngfuncs));
    }
    BootLog("LoadEngine: exit");
}

void IPluginsV4::LoadClient(cl_exportfuncs_t* pExportFuncs) {
    BootLog("LoadClient: enter");
    if (!pExportFuncs) return;
    std::memcpy(&gExportfuncs, pExportFuncs, sizeof(gExportfuncs));
    pExportFuncs->HUD_Init      = &HUD_Init;
    pExportFuncs->HUD_VidInit   = &HUD_VidInit;
    pExportFuncs->HUD_Redraw    = &HUD_Redraw;
    pExportFuncs->HUD_Reset     = &HUD_Reset;
    pExportFuncs->HUD_Shutdown  = &HUD_Shutdown;
    pExportFuncs->HUD_Key_Event = &HUD_Key_Event;
    BootLog("LoadClient: exit");
}

void IPluginsV4::ExitGame(int) {
    IPluginsV4::Shutdown();
}

const char* IPluginsV4::GetVersion(void) {
    return "In4UI v1.4.2 (phase1: !buy SHD Glass)";
}

EXPOSE_SINGLE_INTERFACE(IPluginsV4, IPluginsV4, METAHOOK_PLUGIN_API_VERSION_V4);

BOOL WINAPI DllMain(HINSTANCE hInst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_selfModule = hInst;
        DisableThreadLibraryCalls(hInst);
    }
    return TRUE;
}
