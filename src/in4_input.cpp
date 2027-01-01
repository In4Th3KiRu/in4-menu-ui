#include "in4_input.h"
#include "imgui_scope.h"
#include "in4_state.h"
#include <imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace in4 {

namespace {

HWND           g_hwnd        = nullptr;
WNDPROC        g_origWndProc = nullptr;
ImGuiContext*  g_ctx         = nullptr;
uint32_t       g_toggleVk    = kDefaultHotkey; // 'O' (0x4F) — never touches Home
bool           g_panelOpen        = false;
bool           g_overlayMouse     = false;
bool           g_mouseReleased    = false;
InputCallbacks g_cb               = {};

void ClearImGuiInputs() {
    if (!g_ctx) return;
    ScopedImGuiContext scope(g_ctx);
    ImGuiIO& io = ImGui::GetIO();
    io.ClearInputKeys();
    io.ClearEventsQueue();
    io.MouseDrawCursor = false;
}

void SyncMouseState() {
    const bool wantMouse = g_panelOpen || g_overlayMouse;
    if (wantMouse == g_mouseReleased) return;
    g_mouseReleased = wantMouse;
    if (wantMouse) {
        if (g_ctx) {
            ScopedImGuiContext scope(g_ctx);
            ImGui::GetIO().MouseDrawCursor = true;
        }
        if (g_cb.releaseMouse) g_cb.releaseMouse();
    } else {
        ClearImGuiInputs();
        if (g_cb.captureMouse) g_cb.captureMouse();
    }
}

} // namespace

void InitInput(HWND hwnd, WNDPROC origWndProc, ImGuiContext* ctx, uint32_t toggleVk, InputCallbacks cb) {
    g_hwnd = hwnd;
    g_origWndProc = origWndProc;
    g_ctx = ctx;
    g_toggleVk = (toggleVk != 0 && toggleVk != VK_HOME) ? toggleVk : kDefaultHotkey;
    g_cb = cb;
    g_panelOpen = false;
}

void ShutdownInput() {
    g_panelOpen = false;
    g_overlayMouse = false;
    SyncMouseState();
    g_hwnd = nullptr;
    g_origWndProc = nullptr;
    g_ctx = nullptr;
    g_cb = {};
}

void SetToggleVk(uint32_t vk) {
    // Hard guard: never steal ProjectSvenDivision's Home key
    if (vk == 0 || vk == VK_HOME) return;
    g_toggleVk = vk;
}

uint32_t GetToggleVk() {
    return g_toggleVk;
}

bool IsPanelOpen() {
    return g_panelOpen;
}

void SetPanelOpen(bool open) {
    if (g_panelOpen == open) return;
    g_panelOpen = open;
    SyncMouseState();
    if (open && g_cb.onOpenEdge) {
        g_cb.onOpenEdge();
    } else if (!open && g_cb.onCloseEdge) {
        g_cb.onCloseEdge();
    }
}

bool IsOverlayMouseActive() {
    return g_overlayMouse;
}

void SetOverlayMouseActive(bool active) {
    if (g_overlayMouse == active) return;
    g_overlayMouse = active;
    SyncMouseState();
}

LRESULT CALLBACK In4WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    // Always pass focus loss / window lifecycle through original chain and close panel safely.
    if (msg == WM_KILLFOCUS || (msg == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE)) {
        g_overlayMouse = false;
        SetPanelOpen(false);
        SyncMouseState();
        return CallWindowProcW(g_origWndProc, hwnd, msg, wp, lp);
    }

    // Closed state: ZERO cursor manipulation, ZERO input interception, 100% passthrough.
    // Opening is driven cleanly from GoldSrc HUD_Key_Event so chat/console typing never triggers it.
    if (!g_panelOpen && !g_overlayMouse) {
        return CallWindowProcW(g_origWndProc, hwnd, msg, wp, lp);
    }

    // Close hotkey handling while open (ignore key repeat & search box text input).
    if (g_panelOpen && msg == WM_KEYDOWN && !(lp & 0x40000000L)) {
        if (wp == VK_ESCAPE) {
            SetPanelOpen(false);
            return 1;
        }
        if (static_cast<uint32_t>(wp) == g_toggleVk) {
            bool typingInSearch = false;
            if (g_ctx) {
                ScopedImGuiContext scope(g_ctx);
                typingInSearch = ImGui::GetIO().WantTextInput;
            }
            if (!typingInSearch) {
                SetPanelOpen(false);
                return 1;
            }
        }
    }

    // Secondary overlay (interactive ShowMenu) handling: never trap keyboard navigation!
    if (!g_panelOpen && g_overlayMouse) {
        if (msg == WM_KEYDOWN && !(lp & 0x40000000L)) {
            if (wp == VK_ESCAPE || static_cast<uint32_t>(wp) == g_toggleVk) {
                SetOverlayMouseActive(false);
                if (g_cb.onOverlayCancel) g_cb.onOverlayCancel();
                return 1;
            }
        }
        if (msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP || msg == WM_CHAR) {
            return CallWindowProcW(g_origWndProc, hwnd, msg, wp, lp);
        }
    }

    // Keep cursor clean while panel is open (software cursor drawn by ImGui when MouseDrawCursor=true).
    if (msg == WM_SETCURSOR && LOWORD(lp) == HTCLIENT) {
        bool drawSoftCursor = false;
        if (g_ctx) {
            ScopedImGuiContext scope(g_ctx);
            drawSoftCursor = ImGui::GetIO().MouseDrawCursor;
        }
        SetCursor(drawSoftCursor ? nullptr : LoadCursorA(nullptr, IDC_ARROW));
        return TRUE;
    }

    // Open state: dispatch to our isolated ImGuiContext* only.
    if (g_ctx) {
        ScopedImGuiContext scope(g_ctx);
        ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp);
    }

    // Swallow only mouse/keyboard messages while open; pass system/paint/resize messages through.
    switch (msg) {
        case WM_MOUSEMOVE:
        case WM_NCMOUSEMOVE:
        case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
        case WM_XBUTTONDOWN: case WM_XBUTTONUP: case WM_XBUTTONDBLCLK:
        case WM_MOUSEWHEEL:  case WM_MOUSEHWHEEL:
        case WM_KEYDOWN:     case WM_KEYUP:
        case WM_SYSKEYDOWN:  case WM_SYSKEYUP:
        case WM_CHAR:
            return 1;
        default:
            return CallWindowProcW(g_origWndProc, hwnd, msg, wp, lp);
    }
}

} // namespace in4
