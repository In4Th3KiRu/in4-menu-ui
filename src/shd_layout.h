#pragma once
#include <algorithm>
#include <cmath>

namespace in4 {

// Computes the centered SHD main panel rect targeting ~82% width x ~80% height
// across 16:9, 16:10, and 4:3 displays, while capping aspect ratio on ultrawide (21:9+).
inline void ComputeMainPanelRect(float dispW, float dispH,
                                 float& outX, float& outY,
                                 float& outW, float& outH) noexcept {
    constexpr float kWidthRatio  = 0.82f;
    constexpr float kHeightRatio = 0.80f;
    constexpr float kMaxAspect   = 1.88f; // Allows full 82%x80% on 16:9 (1.82) & 16:10 (1.64), guards 21:9+
    constexpr float kMargin      = 24.0f;

    float safeW = std::max(320.0f, dispW - kMargin);
    float safeH = std::max(240.0f, dispH - kMargin);

    float w = std::min(safeW, dispW * kWidthRatio);
    float h = std::min(safeH, dispH * kHeightRatio);

    if (h > 0.0f && w > h * kMaxAspect) {
        w = h * kMaxAspect;
    }

    // Clamp sensible floor when screen permits
    w = std::min(safeW, std::max(std::min(safeW, 680.0f), w));
    h = std::min(safeH, std::max(std::min(safeH, 460.0f), h));

    outW = std::floor(w);
    outH = std::floor(h);
    outX = std::floor((dispW - outW) * 0.5f);
    outY = std::floor((dispH - outH) * 0.5f);
}

// Logical reference panel is 1120x700 (base font 16px).
// Scales smoothly for 720p, 1080p, 1200p, 1440p, 2880x1800, and 4K.
inline float ComputeUiScale(float panelW, float panelH) noexcept {
    const float sx = panelW / 1120.0f;
    const float sy = panelH / 700.0f;
    return std::clamp(std::min(sx, sy), 0.85f, 2.20f);
}

} // namespace in4
