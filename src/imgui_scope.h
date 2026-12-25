#pragma once
#include <imgui.h>

namespace in4 {

// Always guard every ImGui call with our own isolated ImGuiContext*.
// Prevents cross-plugin state corruption if ProjectSvenDivision (or another ImGui plugin)
// is loaded in the same Sven Co-op client process.
struct ScopedImGuiContext {
    ImGuiContext* prev = nullptr;

    explicit ScopedImGuiContext(ImGuiContext* mine) noexcept {
        prev = ImGui::GetCurrentContext();
        ImGui::SetCurrentContext(mine);
    }

    ~ScopedImGuiContext() noexcept {
        ImGui::SetCurrentContext(prev);
    }

    ScopedImGuiContext(const ScopedImGuiContext&) = delete;
    ScopedImGuiContext& operator=(const ScopedImGuiContext&) = delete;
};

} // namespace in4
