#include "shd_blur.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <cstddef>

namespace in4 {

namespace {

using GLchar = char;
using GLsizeiptr = ptrdiff_t;

constexpr GLenum kGL_VERTEX_SHADER               = 0x8B31;
constexpr GLenum kGL_FRAGMENT_SHADER             = 0x8B30;
constexpr GLenum kGL_COMPILE_STATUS              = 0x8B81;
constexpr GLenum kGL_LINK_STATUS                 = 0x8B82;
constexpr GLenum kGL_ARRAY_BUFFER                = 0x8892;
constexpr GLenum kGL_STATIC_DRAW                 = 0x88E4;
constexpr GLenum kGL_TEXTURE0                    = 0x84C0;
constexpr GLenum kGL_ACTIVE_TEXTURE              = 0x84E0;
constexpr GLenum kGL_CURRENT_PROGRAM             = 0x8B8D;
constexpr GLenum kGL_ARRAY_BUFFER_BINDING        = 0x8894;
constexpr GLenum kGL_VERTEX_ARRAY_BINDING        = 0x85B5;
constexpr GLenum kGL_FRAMEBUFFER                 = 0x8D40;
constexpr GLenum kGL_READ_FRAMEBUFFER            = 0x8CA8;
constexpr GLenum kGL_DRAW_FRAMEBUFFER            = 0x8CA9;
constexpr GLenum kGL_DRAW_FRAMEBUFFER_BINDING    = 0x8CA6;
constexpr GLenum kGL_READ_FRAMEBUFFER_BINDING    = 0x8CAA;
constexpr GLenum kGL_COLOR_ATTACHMENT0           = 0x8CE0;
constexpr GLenum kGL_FRAMEBUFFER_COMPLETE        = 0x8CD5;
constexpr GLenum kGL_CLAMP_TO_EDGE               = 0x812F;
constexpr GLenum kGL_SAMPLER_BINDING             = 0x8919;
constexpr GLenum kGL_FRAMEBUFFER_SRGB            = 0x8DB9;

struct GlProcs {
    bool loaded = false;
    GLuint (APIENTRY* CreateShader)(GLenum) = nullptr;
    void   (APIENTRY* ShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*) = nullptr;
    void   (APIENTRY* CompileShader)(GLuint) = nullptr;
    void   (APIENTRY* GetShaderiv)(GLuint, GLenum, GLint*) = nullptr;
    void   (APIENTRY* DeleteShader)(GLuint) = nullptr;
    GLuint (APIENTRY* CreateProgram)(void) = nullptr;
    void   (APIENTRY* AttachShader)(GLuint, GLuint) = nullptr;
    void   (APIENTRY* BindAttribLocation)(GLuint, GLuint, const GLchar*) = nullptr;
    void   (APIENTRY* LinkProgram)(GLuint) = nullptr;
    void   (APIENTRY* GetProgramiv)(GLuint, GLenum, GLint*) = nullptr;
    void   (APIENTRY* DeleteProgram)(GLuint) = nullptr;
    void   (APIENTRY* UseProgram)(GLuint) = nullptr;
    GLint  (APIENTRY* GetUniformLocation)(GLuint, const GLchar*) = nullptr;
    void   (APIENTRY* Uniform1i)(GLint, GLint) = nullptr;
    void   (APIENTRY* Uniform2f)(GLint, GLfloat, GLfloat) = nullptr;
    void   (APIENTRY* GenVertexArrays)(GLsizei, GLuint*) = nullptr;
    void   (APIENTRY* DeleteVertexArrays)(GLsizei, const GLuint*) = nullptr;
    void   (APIENTRY* BindVertexArray)(GLuint) = nullptr;
    void   (APIENTRY* GenBuffers)(GLsizei, GLuint*) = nullptr;
    void   (APIENTRY* DeleteBuffers)(GLsizei, const GLuint*) = nullptr;
    void   (APIENTRY* BindBuffer)(GLenum, GLuint) = nullptr;
    void   (APIENTRY* BufferData)(GLenum, GLsizeiptr, const void*, GLenum) = nullptr;
    void   (APIENTRY* EnableVertexAttribArray)(GLuint) = nullptr;
    void   (APIENTRY* VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
    void   (APIENTRY* ActiveTexture)(GLenum) = nullptr;
    void   (APIENTRY* GenFramebuffers)(GLsizei, GLuint*) = nullptr;
    void   (APIENTRY* DeleteFramebuffers)(GLsizei, const GLuint*) = nullptr;
    void   (APIENTRY* BindFramebuffer)(GLenum, GLuint) = nullptr;
    void   (APIENTRY* FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = nullptr;
    GLenum (APIENTRY* CheckFramebufferStatus)(GLenum) = nullptr;
    void   (APIENTRY* BindSampler)(GLuint, GLuint) = nullptr;

    template <typename T>
    static void Fetch(T& dst, const char* name) {
        dst = reinterpret_cast<T>(wglGetProcAddress(name));
    }

    bool Ensure() {
        if (loaded) return CreateProgram != nullptr;
        loaded = true;
        Fetch(CreateShader,            "glCreateShader");
        Fetch(ShaderSource,            "glShaderSource");
        Fetch(CompileShader,           "glCompileShader");
        Fetch(GetShaderiv,             "glGetShaderiv");
        Fetch(DeleteShader,            "glDeleteShader");
        Fetch(CreateProgram,           "glCreateProgram");
        Fetch(AttachShader,            "glAttachShader");
        Fetch(BindAttribLocation,      "glBindAttribLocation");
        Fetch(LinkProgram,             "glLinkProgram");
        Fetch(GetProgramiv,            "glGetProgramiv");
        Fetch(DeleteProgram,           "glDeleteProgram");
        Fetch(UseProgram,              "glUseProgram");
        Fetch(GetUniformLocation,      "glGetUniformLocation");
        Fetch(Uniform1i,               "glUniform1i");
        Fetch(Uniform2f,               "glUniform2f");
        Fetch(GenVertexArrays,         "glGenVertexArrays");
        Fetch(DeleteVertexArrays,      "glDeleteVertexArrays");
        Fetch(BindVertexArray,         "glBindVertexArray");
        Fetch(GenBuffers,              "glGenBuffers");
        Fetch(DeleteBuffers,           "glDeleteBuffers");
        Fetch(BindBuffer,              "glBindBuffer");
        Fetch(BufferData,              "glBufferData");
        Fetch(EnableVertexAttribArray, "glEnableVertexAttribArray");
        Fetch(VertexAttribPointer,     "glVertexAttribPointer");
        Fetch(ActiveTexture,           "glActiveTexture");
        Fetch(GenFramebuffers,         "glGenFramebuffers");
        Fetch(DeleteFramebuffers,      "glDeleteFramebuffers");
        Fetch(BindFramebuffer,         "glBindFramebuffer");
        Fetch(FramebufferTexture2D,    "glFramebufferTexture2D");
        Fetch(CheckFramebufferStatus,  "glCheckFramebufferStatus");
        Fetch(BindSampler,             "glBindSampler");

        return CreateShader && ShaderSource && CompileShader && GetShaderiv && DeleteShader
            && CreateProgram && AttachShader && LinkProgram && GetProgramiv && DeleteProgram
            && UseProgram && GetUniformLocation && Uniform1i && Uniform2f
            && GenVertexArrays && DeleteVertexArrays && BindVertexArray
            && GenBuffers && DeleteBuffers && BindBuffer && BufferData
            && EnableVertexAttribArray && VertexAttribPointer && ActiveTexture
            && GenFramebuffers && DeleteFramebuffers && BindFramebuffer
            && FramebufferTexture2D && CheckFramebufferStatus;
    }
};

GlProcs g_gl;

const char* kVertSrc = R"(#version 130
in vec2 aPos;
in vec2 aUv;
out vec2 vUv;
void main() {
    vUv = aUv;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

const char* kFragSrc = R"(#version 130
in vec2 vUv;
out vec4 FragColor;
uniform sampler2D uTex;
uniform vec2 uTexel;
uniform vec2 uDir;
void main() {
    vec2 step1 = uDir * uTexel * 1.5;
    vec2 step2 = uDir * uTexel * 3.5;
    vec3 sum = texture(uTex, vUv).rgb * 0.227027;
    sum += texture(uTex, clamp(vUv + step1, 0.002, 0.998)).rgb * 0.316216;
    sum += texture(uTex, clamp(vUv - step1, 0.002, 0.998)).rgb * 0.316216;
    sum += texture(uTex, clamp(vUv + step2, 0.002, 0.998)).rgb * 0.070270;
    sum += texture(uTex, clamp(vUv - step2, 0.002, 0.998)).rgb * 0.070270;
    FragColor = vec4(sum, 1.0);
}
)";

GLuint CompileShader(GLenum type, const char* src) {
    GLuint s = g_gl.CreateShader(type);
    g_gl.ShaderSource(s, 1, &src, nullptr);
    g_gl.CompileShader(s);
    GLint ok = 0;
    g_gl.GetShaderiv(s, kGL_COMPILE_STATUS, &ok);
    if (!ok) {
        g_gl.DeleteShader(s);
        return 0;
    }
    return s;
}

GLuint CreateLinearTex(int w, int h) {
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, kGL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, kGL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    return t;
}

} // namespace

bool ShdBackdropBlur::Init() {
    if (inited_) return true;
    if (failed_) return false;
    if (!g_gl.Ensure()) { failed_ = true; return false; }

    GLint prevProg = 0, prevVao = 0, prevVbo = 0;
    glGetIntegerv(kGL_CURRENT_PROGRAM, &prevProg);
    glGetIntegerv(kGL_VERTEX_ARRAY_BINDING, &prevVao);
    glGetIntegerv(kGL_ARRAY_BUFFER_BINDING, &prevVbo);

    GLuint vs = CompileShader(kGL_VERTEX_SHADER, kVertSrc);
    GLuint fs = CompileShader(kGL_FRAGMENT_SHADER, kFragSrc);
    if (!vs || !fs) {
        if (vs) g_gl.DeleteShader(vs);
        if (fs) g_gl.DeleteShader(fs);
        failed_ = true;
        return false;
    }

    prog_ = g_gl.CreateProgram();
    g_gl.AttachShader(prog_, vs);
    g_gl.AttachShader(prog_, fs);
    if (g_gl.BindAttribLocation) {
        g_gl.BindAttribLocation(prog_, 0, "aPos");
        g_gl.BindAttribLocation(prog_, 1, "aUv");
    }
    g_gl.LinkProgram(prog_);
    g_gl.DeleteShader(vs);
    g_gl.DeleteShader(fs);

    GLint ok = 0;
    g_gl.GetProgramiv(prog_, kGL_LINK_STATUS, &ok);
    if (!ok) {
        g_gl.DeleteProgram(prog_);
        prog_ = 0;
        failed_ = true;
        return false;
    }

    locTex_   = g_gl.GetUniformLocation(prog_, "uTex");
    locTexel_ = g_gl.GetUniformLocation(prog_, "uTexel");
    locDir_   = g_gl.GetUniformLocation(prog_, "uDir");

    // Fullscreen quad: (pos.x, pos.y, uv.x, uv.y)
    const float verts[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
    };

    g_gl.GenVertexArrays(1, &vao_);
    g_gl.GenBuffers(1, &vbo_);
    g_gl.BindVertexArray(vao_);
    g_gl.BindBuffer(kGL_ARRAY_BUFFER, vbo_);
    g_gl.BufferData(kGL_ARRAY_BUFFER, sizeof(verts), verts, kGL_STATIC_DRAW);
    g_gl.EnableVertexAttribArray(0);
    g_gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
    g_gl.EnableVertexAttribArray(1);
    g_gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

    g_gl.BindBuffer(kGL_ARRAY_BUFFER, static_cast<GLuint>(prevVbo));
    g_gl.BindVertexArray(static_cast<GLuint>(prevVao));
    g_gl.UseProgram(static_cast<GLuint>(prevProg));

    inited_ = true;
    return true;
}

bool ShdBackdropBlur::EnsureTargets(int sw, int sh) {
    int bw = std::max(16, sw / 4);
    int bh = std::max(16, sh / 4);
    if (srcW_ == sw && srcH_ == sh && blurW_ == bw && blurH_ == bh && srcTex_ && fboA_ && fboB_) {
        return true;
    }

    if (srcTex_) { glDeleteTextures(1, &srcTex_); srcTex_ = 0; }
    if (texA_)   { glDeleteTextures(1, &texA_);   texA_   = 0; }
    if (texB_)   { glDeleteTextures(1, &texB_);   texB_   = 0; }
    if (fboA_)   { g_gl.DeleteFramebuffers(1, &fboA_); fboA_ = 0; }
    if (fboB_)   { g_gl.DeleteFramebuffers(1, &fboB_); fboB_ = 0; }

    srcTex_ = CreateLinearTex(sw, sh);
    texA_   = CreateLinearTex(bw, bh);
    texB_   = CreateLinearTex(bw, bh);

    g_gl.GenFramebuffers(1, &fboA_);
    g_gl.BindFramebuffer(kGL_DRAW_FRAMEBUFFER, fboA_);
    g_gl.FramebufferTexture2D(kGL_DRAW_FRAMEBUFFER, kGL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texA_, 0);
    bool okA = (g_gl.CheckFramebufferStatus(kGL_DRAW_FRAMEBUFFER) == kGL_FRAMEBUFFER_COMPLETE);

    g_gl.GenFramebuffers(1, &fboB_);
    g_gl.BindFramebuffer(kGL_DRAW_FRAMEBUFFER, fboB_);
    g_gl.FramebufferTexture2D(kGL_DRAW_FRAMEBUFFER, kGL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texB_, 0);
    bool okB = (g_gl.CheckFramebufferStatus(kGL_DRAW_FRAMEBUFFER) == kGL_FRAMEBUFFER_COMPLETE);

    if (!okA || !okB) {
        return false;
    }

    srcW_ = sw; srcH_ = sh;
    blurW_ = bw; blurH_ = bh;
    return true;
}

void ShdBackdropBlur::InvalidateCache() {
    lastCaptureSec_ = -1.0;
    lastCapX_ = lastCapY_ = lastCapW_ = lastCapH_ = -1;
}

unsigned int ShdBackdropBlur::CaptureAndBlur(int x, int y, int w, int h, int fbW, int fbH, double nowSec) {
    if (w <= 8 || h <= 8 || fbW <= 8 || fbH <= 8) return 0;
    if (!Init()) return 0;

    int cx = std::max(0, std::min(x, fbW - 1));
    int cy = std::max(0, std::min(y, fbH - 1));
    int cw = std::min(w, fbW - cx);
    int ch = std::min(h, fbH - cy);
    if (cw <= 8 || ch <= 8) return 0;

    // Throttle backbuffer capture + blur to ~20 Hz when region is unchanged to avoid GPU stalls.
    if (texB_ != 0 && nowSec >= 0.0 && lastCaptureSec_ >= 0.0
        && (nowSec - lastCaptureSec_) >= 0.0 && (nowSec - lastCaptureSec_) < 0.05
        && cx == lastCapX_ && cy == lastCapY_ && cw == lastCapW_ && ch == lastCapH_) {
        return texB_;
    }
    int glY = fbH - (cy + ch);

    // Save all GL states we touch
    GLint prevReadFbo = 0, prevDrawFbo = 0, prevReadBuf = GL_BACK, prevProg = 0, prevVao = 0, prevVbo = 0;
    GLint prevActive = kGL_TEXTURE0, prevTex = 0, prevSamp = 0;
    GLint prevVp[4] = {}, prevScissor[4] = {};
    GLboolean prevBlend = glIsEnabled(GL_BLEND);
    GLboolean prevDepth = glIsEnabled(GL_DEPTH_TEST);
    GLboolean prevCull  = glIsEnabled(GL_CULL_FACE);
    GLboolean prevScis  = glIsEnabled(GL_SCISSOR_TEST);
    GLboolean prevSrgb  = glIsEnabled(kGL_FRAMEBUFFER_SRGB);

    glGetIntegerv(kGL_READ_FRAMEBUFFER_BINDING, &prevReadFbo);
    glGetIntegerv(kGL_DRAW_FRAMEBUFFER_BINDING, &prevDrawFbo);
    glGetIntegerv(GL_READ_BUFFER, &prevReadBuf);
    glGetIntegerv(kGL_CURRENT_PROGRAM, &prevProg);
    glGetIntegerv(kGL_VERTEX_ARRAY_BINDING, &prevVao);
    glGetIntegerv(kGL_ARRAY_BUFFER_BINDING, &prevVbo);
    glGetIntegerv(kGL_ACTIVE_TEXTURE, &prevActive);
    glGetIntegerv(GL_VIEWPORT, prevVp);
    glGetIntegerv(GL_SCISSOR_BOX, prevScissor);

    g_gl.ActiveTexture(kGL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
    if (g_gl.BindSampler) {
        glGetIntegerv(kGL_SAMPLER_BINDING, &prevSamp);
        g_gl.BindSampler(0, 0);
    }

    unsigned int outTex = 0;
    if (EnsureTargets(cw, ch)) {
        // Capture the live game backbuffer behind our window (force GL_BACK read buffer)
        g_gl.BindFramebuffer(kGL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);
        glBindTexture(GL_TEXTURE_2D, srcTex_);
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, cx, glY, cw, ch);

        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST);
        if (prevSrgb) glDisable(kGL_FRAMEBUFFER_SRGB);
        glViewport(0, 0, blurW_, blurH_);

        g_gl.UseProgram(prog_);
        g_gl.BindVertexArray(vao_);
        g_gl.Uniform1i(locTex_, 0);
        g_gl.Uniform2f(locTexel_, 1.0f / static_cast<float>(blurW_), 1.0f / static_cast<float>(blurH_));

        // Pass 1: horizontal blur (src -> fboA)
        g_gl.BindFramebuffer(kGL_DRAW_FRAMEBUFFER, fboA_);
        glBindTexture(GL_TEXTURE_2D, srcTex_);
        g_gl.Uniform2f(locDir_, 1.0f, 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // Pass 2: vertical blur (texA -> fboB)
        g_gl.BindFramebuffer(kGL_DRAW_FRAMEBUFFER, fboB_);
        glBindTexture(GL_TEXTURE_2D, texA_);
        g_gl.Uniform2f(locDir_, 0.0f, 1.0f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // Pass 3: second horizontal (texB -> fboA)
        g_gl.BindFramebuffer(kGL_DRAW_FRAMEBUFFER, fboA_);
        glBindTexture(GL_TEXTURE_2D, texB_);
        g_gl.Uniform2f(locDir_, 1.4f, 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // Pass 4: second vertical (texA -> fboB) for silky SvenDivision-style frost
        g_gl.BindFramebuffer(kGL_DRAW_FRAMEBUFFER, fboB_);
        glBindTexture(GL_TEXTURE_2D, texA_);
        g_gl.Uniform2f(locDir_, 0.0f, 1.4f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        outTex = texB_;
        lastCaptureSec_ = nowSec;
        lastCapX_ = cx;
        lastCapY_ = cy;
        lastCapW_ = cw;
        lastCapH_ = ch;
    }

    // Restore every single GL state cleanly
    if (prevSrgb)  glEnable(kGL_FRAMEBUFFER_SRGB);
    if (prevBlend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    if (prevDepth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (prevCull)  glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
    if (prevScis)  glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    glViewport(prevVp[0], prevVp[1], prevVp[2], prevVp[3]);
    glScissor(prevScissor[0], prevScissor[1], prevScissor[2], prevScissor[3]);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prevTex));
    if (g_gl.BindSampler) g_gl.BindSampler(0, static_cast<GLuint>(prevSamp));
    g_gl.ActiveTexture(static_cast<GLenum>(prevActive));
    g_gl.BindBuffer(kGL_ARRAY_BUFFER, static_cast<GLuint>(prevVbo));
    g_gl.BindVertexArray(static_cast<GLuint>(prevVao));
    g_gl.UseProgram(static_cast<GLuint>(prevProg));
    g_gl.BindFramebuffer(kGL_READ_FRAMEBUFFER, static_cast<GLuint>(prevReadFbo));
    g_gl.BindFramebuffer(kGL_DRAW_FRAMEBUFFER, static_cast<GLuint>(prevDrawFbo));
    glReadBuffer(static_cast<GLenum>(prevReadBuf));

    return outTex;
}

void ShdBackdropBlur::Shutdown() {
    if (srcTex_) { glDeleteTextures(1, &srcTex_); srcTex_ = 0; }
    if (texA_)   { glDeleteTextures(1, &texA_);   texA_   = 0; }
    if (texB_)   { glDeleteTextures(1, &texB_);   texB_   = 0; }
    if (fboA_ && g_gl.DeleteFramebuffers) { g_gl.DeleteFramebuffers(1, &fboA_); fboA_ = 0; }
    if (fboB_ && g_gl.DeleteFramebuffers) { g_gl.DeleteFramebuffers(1, &fboB_); fboB_ = 0; }
    if (vbo_  && g_gl.DeleteBuffers)      { g_gl.DeleteBuffers(1, &vbo_); vbo_ = 0; }
    if (vao_  && g_gl.DeleteVertexArrays) { g_gl.DeleteVertexArrays(1, &vao_); vao_ = 0; }
    if (prog_ && g_gl.DeleteProgram)      { g_gl.DeleteProgram(prog_); prog_ = 0; }
    srcW_ = srcH_ = blurW_ = blurH_ = 0;
    InvalidateCache();
    inited_ = false;
    failed_ = false;
}

} // namespace in4
