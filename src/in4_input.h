#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>

struct ImGuiContext;

namespace in4 {

struct InputCallbacks {
    bool (*isGameInputFree)() = nullptr; // true when in active gameplay (not console/chat)
    void (*releaseMouse)() = nullptr;    // edge: closed -> open (called ONCE)
    void (*captureMouse)() = nullptr;    // edge: open -> closed (called ONCE)
    void (*onOpenEdge)() = nullptr;      // optional: send .in4_cmd sync buy
    void (*onCloseEdge)() = nullptr;     // optional: cleanup/log on panel close edge
    void (*onOverlayCancel)() = nullptr; // optional: cancel secondary overlay on ESC/hotkey
};

void InitInput(HWND hwnd, WNDPROC origWndProc, ImGuiContext* ctx, uint32_t toggleVk, InputCallbacks cb);
void ShutdownInput();

void SetToggleVk(uint32_t vk);
uint32_t GetToggleVk();

bool IsPanelOpen();
void SetPanelOpen(bool open);

// Optional secondary mouse capture (e.g. interactive ShowMenu takeover) without opening O-key panel.
bool IsOverlayMouseActive();
void SetOverlayMouseActive(bool active);

// WndProc hook: passes through EVERYTHING when panel is closed; never locks cursor per frame.
LRESULT CALLBACK In4WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

} // namespace in4
