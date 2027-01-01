#pragma once

namespace in4 {

// Lightweight GLSL dual-pass frosted-glass blur behind the active panel rect.
// Zero cost when the panel is closed; saves and restores all OpenGL bindings cleanly.
class ShdBackdropBlur {
public:
    bool Init();
    void Shutdown();

    // Captures the backbuffer region [x, y, w, h] (screen/window top-left coords),
    // blurs it into an internal 1/4-res texture, and returns its GL texture ID (0 on failure).
    // Passing nowSec >= 0 throttles recapture to ~20 Hz (50ms) when region is unchanged.
    unsigned int CaptureAndBlur(int x, int y, int w, int h, int fbW, int fbH, double nowSec = -1.0);
    void InvalidateCache();

private:
    bool EnsureTargets(int bw, int bh);

    bool         inited_         = false;
    bool         failed_         = false;
    unsigned int prog_           = 0;
    unsigned int vao_            = 0;
    unsigned int vbo_            = 0;
    unsigned int srcTex_         = 0;
    unsigned int fboA_           = 0;
    unsigned int texA_           = 0;
    unsigned int fboB_           = 0;
    unsigned int texB_           = 0;
    int          locTex_         = -1;
    int          locTexel_       = -1;
    int          locDir_         = -1;
    int          srcW_           = 0;
    int          srcH_           = 0;
    int          blurW_          = 0;
    int          blurH_          = 0;
    double       lastCaptureSec_ = -1.0;
    int          lastCapX_       = -1;
    int          lastCapY_       = -1;
    int          lastCapW_       = -1;
    int          lastCapH_       = -1;
};

} // namespace in4
