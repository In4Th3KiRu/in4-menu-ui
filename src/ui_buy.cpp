#include "ui_buy.h"
#include "in4_net.h"
#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace in4 {

namespace {

// ==================== Unified SHD Glass Palette (aligned with SvenDivision v0.9.20) ====================
// Reusable across !buy / !ult / !aw / !wm / !xp for a single cohesive visual identity.
constexpr ImU32 kShdOrange      = IM_COL32(245, 130, 31, 255);  // #F5821F primary border / active fill / titles
constexpr ImU32 kShdOrangeHover = IM_COL32(255, 154, 61, 255);  // #FF9A3D hover highlight
constexpr ImU32 kShdAmber       = IM_COL32(255, 179, 71, 255);  // #FFB347 prices / section labels
constexpr ImU32 kShdGreen       = IM_COL32(46, 204, 113, 255);  // #2ECC71 matches SvenDivision "总开关: 开"
constexpr ImU32 kShdRed         = IM_COL32(255, 90, 82, 255);   // #FF5A52 error / dead / unaffordable
constexpr ImU32 kShdTextMain    = IM_COL32(238, 242, 246, 255); // #EEF2F6 crisp light text
constexpr ImU32 kShdTextMuted   = IM_COL32(154, 164, 178, 255); // #9AA4B2 secondary label
constexpr ImU32 kShdTextDark    = IM_COL32(18, 22, 28, 255);    // high-contrast text on solid orange fill
constexpr ImU32 kShdHairline    = IM_COL32(82, 92, 108, 175);   // neutral slate hairline divider/border

inline ImU32 GlassCol(int r, int g, int b, float alphaScale) {
    int a = static_cast<int>(std::clamp(alphaScale, 0.0f, 1.0f) * 255.0f + 0.5f);
    return IM_COL32(r, g, b, a);
}

static ShdThemePrefs g_themePrefs;
static int  g_activeCat = -1; // -1 = all items
static char g_searchBuf[64] = "";

std::string FormatMoney(int value) {
    char raw[32];
    std::snprintf(raw, sizeof(raw), "%d", value < 0 ? 0 : value);
    std::string s(raw);
    std::string out;
    out.reserve(s.size() + 4);
    int n = static_cast<int>(s.size());
    for (int i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) out.push_back(',');
        out.push_back(s[i]);
    }
    return "$" + out;
}

bool ContainsCaseInsensitive(const std::string& hay, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    std::string h = hay;
    std::string q = needle;
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return h.find(q) != std::string::npos;
}

// Draws a crisp SHD diamond icon matching SvenDivision header ("◇ SHD // ...")
void DrawShdDiamond(ImDrawList* dl, ImVec2 center, float r, ImU32 col) {
    ImVec2 pts[4] = {
        ImVec2(center.x,     center.y - r),
        ImVec2(center.x + r, center.y),
        ImVec2(center.x,     center.y + r),
        ImVec2(center.x - r, center.y),
    };
    dl->AddPolyline(pts, 4, col, ImDrawFlags_Closed, 1.5f);
}

// Pixel-aligned status pill centered on `centerY`
float DrawAlignedPill(ImDrawList* dl, float x, float centerY, const char* text, ImU32 bgCol, ImU32 borderCol, ImU32 textCol) {
    const float h = 24.0f;
    const float padX = 10.0f;
    ImVec2 ts = ImGui::CalcTextSize(text);
    const float w = ts.x + padX * 2.0f;
    ImVec2 pMin(x, std::floor(centerY - h * 0.5f));
    ImVec2 pMax(x + w, pMin.y + h);
    dl->AddRectFilled(pMin, pMax, bgCol);
    dl->AddRect(pMin, pMax, borderCol, 0.0f, 0, 1.0f);
    dl->AddText(ImVec2(pMin.x + padX, std::floor(centerY - ts.y * 0.5f)), textCol, text);
    return w;
}

float CalcPillWidth(const char* text) {
    return ImGui::CalcTextSize(text).x + 20.0f;
}

void TriggerBuyAction(AppState& state, double nowSec, SendCmdFn sendCmd, int itemIdx) {
    if (!sendCmd || !state.connected || state.shopVerMismatch) return;
    if (state.pendingBuyLock && nowSec < state.pendingLockUntil) return;
    std::string cmd = EncodeBuyCmd(itemIdx);
    if (cmd.empty()) return;
    state.pendingBuyLock = true;
    state.pendingLockUntil = nowSec + 0.8;
    sendCmd(cmd.c_str());
}

void RenderQuickTile(const char* widgetId,
                     const char* badge,
                     const char* title,
                     const char* sub,
                     bool featured,
                     float width,
                     bool enabled,
                     float alpha,
                     AppState& state,
                     double nowSec,
                     SendCmdFn sendCmd,
                     int itemIdx) {
    ImGui::PushID(widgetId);
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = 62.0f;
    ImVec2 sz(width, h);

    if (!enabled) ImGui::BeginDisabled();
    bool clicked = ImGui::InvisibleButton("##tile", sz);
    bool hovered = ImGui::IsItemHovered() && enabled;
    if (!enabled) ImGui::EndDisabled();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 pMax(p.x + sz.x, p.y + sz.y);

    // Single-layer frosted look matching SvenDivision v0.9.20:
    // keep inner card fills light (0.18..0.28) so they NEVER stack to 85% opaque black!
    ImU32 bg = hovered
        ? GlassCol(245, 130, 31, 0.14f)
        : (featured ? GlassCol(245, 130, 31, 0.08f)
                    : GlassCol(16, 20, 26, 0.24f));
    ImU32 barCol = !enabled ? kShdHairline : (featured ? kShdOrange : kShdAmber);
    ImU32 bdrCol = hovered ? kShdOrange : (featured ? IM_COL32(245, 130, 31, 185) : kShdHairline);

    dl->AddRectFilled(p, pMax, bg);
    dl->AddRectFilled(p, ImVec2(p.x + 3.0f, pMax.y), barCol);
    dl->AddRect(p, pMax, bdrCol, 0.0f, 0, 1.0f);

    dl->AddText(ImVec2(p.x + 11.0f, p.y + 8.0f),  enabled ? barCol : kShdTextMuted, badge);
    dl->AddText(ImVec2(p.x + 11.0f, p.y + 25.0f), enabled ? kShdTextMain : kShdTextMuted, title);
    dl->AddText(ImVec2(p.x + 11.0f, p.y + 42.0f), kShdTextMuted, sub);

    if (clicked && enabled) {
        TriggerBuyAction(state, nowSec, sendCmd, itemIdx);
    }
    ImGui::PopID();
}

} // namespace

ShdThemePrefs& GetShdThemePrefs() {
    return g_themePrefs;
}

void GetBuyPanelRect(float dispW, float dispH, float& outX, float& outY, float& outW, float& outH) {
    outW = std::min(960.0f, std::max(660.0f, dispW - 48.0f));
    outH = std::min(640.0f, std::max(460.0f, dispH - 48.0f));
    outX = std::floor((dispW - outW) * 0.5f);
    outY = std::floor((dispH - outH) * 0.5f);
}

void ApplySdivTacticalTheme() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding    = 0.0f;
    s.ChildRounding     = 0.0f;
    s.FrameRounding     = 0.0f;
    s.PopupRounding     = 0.0f;
    s.ScrollbarRounding = 0.0f;
    s.GrabRounding      = 0.0f;
    s.TabRounding       = 0.0f;
    s.WindowBorderSize  = 1.5f;
    s.FrameBorderSize   = 1.0f;
    s.ChildBorderSize   = 1.0f;
    s.WindowPadding     = ImVec2(18.0f, 14.0f);
    s.FramePadding      = ImVec2(10.0f, 6.0f);
    s.ItemSpacing       = ImVec2(8.0f, 8.0f);
    s.ScrollbarSize     = 8.0f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg]             = ImVec4(0.0f, 0.0f, 0.0f, 0.0f); // drawn manually with frosted glass
    c[ImGuiCol_ChildBg]              = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c[ImGuiCol_Border]               = ImGui::ColorConvertU32ToFloat4(kShdOrange);
    c[ImGuiCol_Separator]            = ImGui::ColorConvertU32ToFloat4(kShdHairline);
    c[ImGuiCol_Text]                 = ImGui::ColorConvertU32ToFloat4(kShdTextMain);
    c[ImGuiCol_TextDisabled]         = ImGui::ColorConvertU32ToFloat4(kShdTextMuted);
    c[ImGuiCol_FrameBg]              = ImVec4(0.09f, 0.11f, 0.14f, 0.72f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.14f, 0.17f, 0.21f, 0.85f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.18f, 0.22f, 0.28f, 0.92f);
    c[ImGuiCol_Button]               = ImVec4(0.11f, 0.14f, 0.18f, 0.80f);
    c[ImGuiCol_ButtonHovered]        = ImGui::ColorConvertU32ToFloat4(kShdOrange);
    c[ImGuiCol_ButtonActive]         = ImGui::ColorConvertU32ToFloat4(kShdOrangeHover);
    c[ImGuiCol_SliderGrab]           = ImGui::ColorConvertU32ToFloat4(kShdOrange);
    c[ImGuiCol_SliderGrabActive]     = ImGui::ColorConvertU32ToFloat4(kShdOrangeHover);
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.06f, 0.08f, 0.10f, 0.35f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.45f, 0.49f, 0.56f, 0.65f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImGui::ColorConvertU32ToFloat4(kShdOrange);
}

void RenderBuyPanel(const ShopCatalog& catalog,
                    AppState& state,
                    double nowSec,
                    SendCmdFn sendCmd,
                    bool* requestClose,
                    unsigned int blurTexId) {
    if (state.pendingBuyLock && nowSec >= state.pendingLockUntil) {
        state.pendingBuyLock = false;
    }
    if (state.toast.active && nowSec >= state.toast.expireAt) {
        state.toast.active = false;
    }

    const ImGuiIO& io = ImGui::GetIO();
    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    GetBuyPanelRect(io.DisplaySize.x, io.DisplaySize.y, wx, wy, ww, wh);
    ImGui::SetNextWindowPos(ImVec2(wx, wy), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(ww, wh), ImGuiCond_Always);

    const float glassAlpha = std::clamp(g_themePrefs.glassAlpha, 0.35f, 0.92f);

    // Draw frosted-glass blurred backbuffer + translucent neutral slate tint + SHD orange frame
    ImDrawList* bgDl = ImGui::GetBackgroundDrawList();
    ImVec2 pMin(wx, wy);
    ImVec2 pMax(wx + ww, wy + wh);
    if (g_themePrefs.blurEnabled && blurTexId != 0) {
        // OpenGL FBO textures have origin at bottom-left, so flip V (uv0.y=1, uv1.y=0)
        bgDl->AddImage(static_cast<ImTextureID>(blurTexId), pMin, pMax, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    }
    bgDl->AddRectFilled(pMin, pMax, GlassCol(18, 22, 28, glassAlpha));
    bgDl->AddRect(pMin, pMax, kShdOrange, 0.0f, 0, 1.5f);

    ImGuiWindowFlags winFlags = ImGuiWindowFlags_NoTitleBar
                              | ImGuiWindowFlags_NoResize
                              | ImGuiWindowFlags_NoMove
                              | ImGuiWindowFlags_NoCollapse
                              | ImGuiWindowFlags_NoBackground
                              | ImGuiWindowFlags_NoSavedSettings;

    if (!ImGui::Begin("##in4_buy_terminal", nullptr, winFlags)) {
        ImGui::End();
        return;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    // ==================== Pixel-Aligned SHD Header Bar ====================
    const float headerY = ImGui::GetCursorScreenPos().y;
    const float headerH = 44.0f;

    // Micro kicker line ("◆ SHD // BLACK MESA ARMORY")
    DrawShdDiamond(dl, ImVec2(innerLeft + 5.0f, headerY + 7.0f), 4.5f, kShdOrange);
    dl->AddText(ImVec2(innerLeft + 15.0f, headerY), kShdOrange, "SHD // BLACK MESA ARMORY");

    // Main title row: ONE exact shared vertical baseline for ALL elements!
    const float rowCenterY = headerY + 30.0f;
    const char* titleTxt = "黑山军火终端";
    ImVec2 titleSz = ImGui::CalcTextSize(titleTxt);
    float leftX = innerLeft;
    dl->AddText(ImVec2(leftX, std::floor(rowCenterY - titleSz.y * 0.5f)), kShdTextMain, titleTxt);
    leftX += titleSz.x + 12.0f;

    // Status pill aligned strictly on rowCenterY
    if (!state.connected) {
        leftX += DrawAlignedPill(dl, leftX, rowCenterY, "等待握手 (.in4_hello 1)",
                                 GlassCol(245, 130, 31, 0.20f), kShdOrange, kShdAmber);
    } else if (state.shopVerMismatch) {
        leftX += DrawAlignedPill(dl, leftX, rowCenterY, "图鉴版本不匹配",
                                 GlassCol(255, 90, 82, 0.22f), kShdRed, kShdRed);
    } else {
        leftX += DrawAlignedPill(dl, leftX, rowCenterY, "桥接已连接 v1",
                                 GlassCol(46, 204, 113, 0.90f), kShdGreen, kShdTextDark);
    }

    // Right-aligned group measured from right edge backwards — ZERO overlap, PERFECT vertical alignment!
    float rightX = innerRight;

    const float closeW = 74.0f;
    const float closeH = 26.0f;
    ImVec2 closeMin(rightX - closeW, std::floor(rowCenterY - closeH * 0.5f));
    ImGui::SetCursorScreenPos(closeMin);
    if (ImGui::Button("关闭 [O]", ImVec2(closeW, closeH))) {
        if (requestClose) *requestClose = true;
    }
    rightX = closeMin.x - 14.0f;

    const std::string moneyStr = state.buy.valid ? FormatMoney(state.buy.money) : "$---";
    ImVec2 moneySz = ImGui::CalcTextSize(moneyStr.c_str());
    rightX -= moneySz.x;
    dl->AddText(ImVec2(rightX, std::floor(rowCenterY - moneySz.y * 0.5f)), kShdAmber, moneyStr.c_str());
    rightX -= 12.0f;

    if (state.buy.valid) {
        char apBuf[24];
        std::snprintf(apBuf, sizeof(apBuf), "AP %d", state.buy.maxAp);
        float w = CalcPillWidth(apBuf);
        rightX -= w;
        DrawAlignedPill(dl, rightX, rowCenterY, apBuf,
                        GlassCol(24, 30, 38, 0.65f), kShdHairline, kShdTextMain);
        rightX -= 8.0f;
    }
    if (state.buy.valid && state.buy.HasBounty()) {
        const char* bTxt = "赏金 8 折";
        float w = CalcPillWidth(bTxt);
        rightX -= w;
        DrawAlignedPill(dl, rightX, rowCenterY, bTxt,
                        GlassCol(245, 130, 31, 0.22f), kShdOrange, kShdAmber);
    }

    // Advance cursor cleanly past the full header
    ImGui::SetCursorScreenPos(ImVec2(innerLeft, headerY + headerH + 6.0f));
    ImVec2 divPos = ImGui::GetCursorScreenPos();
    dl->AddLine(ImVec2(innerLeft, divPos.y), ImVec2(innerRight, divPos.y), kShdOrange, 1.0f);
    ImGui::Dummy(ImVec2(innerW, 8.0f));

    if (state.connected && state.buy.valid && !state.buy.IsAlive()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kShdRed);
        ImGui::TextUnformatted("当前处于阵亡状态：复活后方可购买装备（可正常浏览筛选）。");
        ImGui::PopStyleColor();
    }

    // ==================== Pinned Quick Actions ($3000 all & $10000 full preserved!) ====================
    const bool canTransact = state.connected && !state.shopVerMismatch && state.buy.valid && state.buy.IsAlive() && !state.pendingBuyLock;
    const ShopItem* itAll  = catalog.FindById("all");
    const ShopItem* itFull = catalog.FindById("full");
    const ShopItem* itLast = state.buy.HasLast() ? catalog.FindByIdx(state.buy.lastIdx) : nullptr;

    const float alpha = glassAlpha; (void)alpha;
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float tileW = (innerW - gap * 3.0f) * 0.25f;

    {
        const int baseP = itAll ? itAll->price : 3000;
        const int finP  = state.buy.valid ? state.buy.FinalPrice(baseP) : baseP;
        const std::string sub = FormatMoney(finP) + " · 含满弹/血/甲";
        const bool ok = canTransact && itAll && state.buy.money >= finP;
        RenderQuickTile("qa_all", "SHD CORE PACK", "[高火力神装] 核心套装", sub.c_str(),
                        true, tileW, ok, glassAlpha, state, nowSec, sendCmd, itAll ? itAll->idx : 20);
    }
    ImGui::SameLine();
    {
        const int baseP = itFull ? itFull->price : 10000;
        const int finP  = state.buy.valid ? state.buy.FinalPrice(baseP) : baseP;
        const std::string sub = FormatMoney(finP) + " · 27件全武器";
        const bool ok = canTransact && itFull && state.buy.money >= finP;
        RenderQuickTile("qa_full", "ARSENAL COMPLETE", "[全图鉴满配] 全部武器", sub.c_str(),
                        true, tileW, ok, glassAlpha, state, nowSec, sendCmd, itFull ? itFull->idx : 21);
    }
    ImGui::SameLine();
    {
        const std::string sub = itLast ? itLast->name : "暂无购买记录";
        const bool ok = canTransact && itLast != nullptr;
        RenderQuickTile("qa_rebuy", "LAST LOADOUT", "一键重买 (!rebuy)", sub.c_str(),
                        false, tileW, ok, glassAlpha, state, nowSec, sendCmd, kItemIdxRebuy);
    }
    ImGui::SameLine();
    {
        const bool ok = state.connected && !state.shopVerMismatch && !state.pendingBuyLock;
        RenderQuickTile("qa_rtd", "FREE FORTUNE", "幸运骰子 (!rtd)", "免费 · 45s 冷却",
                        false, tileW, ok, glassAlpha, state, nowSec, sendCmd, kItemIdxRtd);
    }

    // ==================== SvenDivision-Style Underline Category Tabs + Search ====================
    const float tabBarY = ImGui::GetCursorScreenPos().y + 2.0f;
    const float tabH = 28.0f;
    float tabX = innerLeft;

    auto DrawUnderlineTab = [&](int catId, const char* label) {
        const bool active = (g_activeCat == catId);
        ImVec2 ts = ImGui::CalcTextSize(label);
        const float tw = ts.x + 24.0f;
        ImGui::SetCursorScreenPos(ImVec2(tabX, tabBarY));
        ImGui::PushID(catId + 100);
        bool clicked = ImGui::InvisibleButton("##tab", ImVec2(tw, tabH));
        bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();

        if (active) {
            dl->AddRectFilled(ImVec2(tabX, tabBarY), ImVec2(tabX + tw, tabBarY + tabH), GlassCol(245, 130, 31, 0.14f));
            dl->AddLine(ImVec2(tabX, tabBarY + tabH - 1.0f), ImVec2(tabX + tw, tabBarY + tabH - 1.0f), kShdOrange, 2.0f);
        } else if (hovered) {
            dl->AddRectFilled(ImVec2(tabX, tabBarY), ImVec2(tabX + tw, tabBarY + tabH), GlassCol(255, 255, 255, 0.06f));
        }
        dl->AddText(ImVec2(tabX + 12.0f, std::floor(tabBarY + (tabH - ts.y) * 0.5f)),
                    active ? kShdOrange : (hovered ? kShdTextMain : kShdTextMuted), label);
        if (clicked) g_activeCat = catId;
        tabX += tw + 2.0f;
    };

    DrawUnderlineTab(-1, "全部 (28)");
    DrawUnderlineTab(0,  "主战枪械 (9)");
    DrawUnderlineTab(1,  "重火力/特殊 (10)");
    DrawUnderlineTab(2,  "补给/装备 (9)");

    const float searchW = 220.0f;
    ImGui::SetCursorScreenPos(ImVec2(innerRight - searchW, tabBarY + 1.0f));
    ImGui::SetNextItemWidth(searchW);
    ImGui::InputTextWithHint("##search", "搜索武器 / id / 标签...", g_searchBuf, sizeof(g_searchBuf));

    dl->AddLine(ImVec2(innerLeft, tabBarY + tabH), ImVec2(innerRight, tabBarY + tabH), kShdHairline, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerLeft, tabBarY + tabH + 8.0f));

    // ==================== 2-Column Translucent Card Grid ====================
    const float footerH = 34.0f;
    const float gridH = std::max(160.0f, ImGui::GetContentRegionAvail().y - footerH);
    ImGui::PushStyleColor(ImGuiCol_Border, kShdHairline);
    ImGui::BeginChild("##shop_grid", ImVec2(innerW, gridH), true);
    ImGui::PopStyleColor();

    const float gridInnerW = ImGui::GetContentRegionAvail().x;
    const float cardGap = 8.0f;
    const float cardW = (gridInnerW - cardGap) * 0.5f;
    const float cardH = 62.0f;
    int col = 0;

    ImDrawList* cdl = ImGui::GetWindowDrawList();
    for (const auto& it : catalog.items) {
        if (g_activeCat >= 0 && it.cat != g_activeCat) continue;
        if (g_searchBuf[0] != '\0') {
            if (!ContainsCaseInsensitive(it.id, g_searchBuf)
                && !ContainsCaseInsensitive(it.name, g_searchBuf)
                && !ContainsCaseInsensitive(it.tag, g_searchBuf)
                && !ContainsCaseInsensitive(it.ammo, g_searchBuf)) {
                continue;
            }
        }

        if (col == 1) ImGui::SameLine(0.0f, cardGap);
        ImGui::PushID(it.idx);

        ImVec2 cp = ImGui::GetCursorScreenPos();
        ImVec2 cMax(cp.x + cardW, cp.y + cardH);
        const int finP = state.buy.valid ? state.buy.FinalPrice(it.price) : it.price;
        const bool affordable = !state.buy.valid || state.buy.money >= finP;
        const bool buyEnabled = canTransact && affordable;

        bool hovered = ImGui::IsMouseHoveringRect(cp, cMax);
        // Light inner card tint (0.22..0.28) so the single 0.60 frosted glass layer stays uniform & airy
        ImU32 cardBg = hovered
            ? GlassCol(245, 130, 31, 0.13f)
            : (it.featured ? GlassCol(245, 130, 31, 0.07f)
                           : GlassCol(16, 20, 26, 0.24f));
        ImU32 bdr = hovered ? kShdOrange : (it.featured ? IM_COL32(245, 130, 31, 165) : kShdHairline);
        ImU32 bar = it.featured ? kShdOrange : (it.cat == 1 ? kShdAmber : IM_COL32(130, 145, 165, 175));

        cdl->AddRectFilled(cp, cMax, cardBg);
        cdl->AddRectFilled(cp, ImVec2(cp.x + 3.0f, cMax.y), bar);
        cdl->AddRect(cp, cMax, bdr, 0.0f, 0, 1.0f);

        cdl->AddText(ImVec2(cp.x + 11.0f, cp.y + 10.0f), kShdTextMain, it.name.c_str());
        std::string meta = (it.tag.empty() ? "" : ("[" + it.tag + "]  ")) + it.ammo;
        cdl->AddText(ImVec2(cp.x + 11.0f, cp.y + 34.0f), kShdTextMuted, meta.c_str());

        const std::string priceStr = FormatMoney(finP);
        ImVec2 ps = ImGui::CalcTextSize(priceStr.c_str());
        const float btnW = 68.0f;
        const float btnH = 26.0f;
        const bool hasDisc = state.buy.valid && state.buy.HasBounty();
        if (hasDisc) {
            std::string oldStr = FormatMoney(it.price);
            ImVec2 os = ImGui::CalcTextSize(oldStr.c_str());
            ImVec2 op(cMax.x - btnW - os.x - 18.0f, cp.y + 11.0f);
            cdl->AddText(op, kShdTextMuted, oldStr.c_str());
            cdl->AddLine(ImVec2(op.x, op.y + os.y * 0.55f), ImVec2(op.x + os.x, op.y + os.y * 0.55f), kShdTextMuted, 1.0f);
            cdl->AddText(ImVec2(cMax.x - btnW - ps.x - 18.0f, cp.y + 32.0f),
                         affordable ? kShdAmber : kShdRed, priceStr.c_str());
        } else {
            cdl->AddText(ImVec2(cMax.x - btnW - ps.x - 18.0f, cp.y + std::floor((cardH - ps.y) * 0.5f)),
                         affordable ? kShdAmber : kShdRed, priceStr.c_str());
        }

        ImGui::SetCursorScreenPos(ImVec2(cMax.x - btnW - 10.0f, cp.y + std::floor((cardH - btnH) * 0.5f)));
        if (!buyEnabled) ImGui::BeginDisabled();
        bool btnHov = ImGui::IsMouseHoveringRect(
            ImVec2(cMax.x - btnW - 10.0f, cp.y + std::floor((cardH - btnH) * 0.5f)),
            ImVec2(cMax.x - 10.0f, cp.y + std::floor((cardH + btnH) * 0.5f)));
        const bool pushedBuyText = buyEnabled && btnHov;
        if (pushedBuyText) ImGui::PushStyleColor(ImGuiCol_Text, kShdTextDark);
        if (ImGui::Button("购买", ImVec2(btnW, btnH))) {
            TriggerBuyAction(state, nowSec, sendCmd, it.idx);
        }
        if (pushedBuyText) ImGui::PopStyleColor();
        if (!buyEnabled) ImGui::EndDisabled();

        ImGui::SetCursorScreenPos(cp);
        ImGui::Dummy(ImVec2(cardW, cardH));

        ImGui::PopID();
        col = 1 - col;
    }

    ImGui::EndChild();

    // ==================== Bottom Status / Toast + Glass Controls ====================
    const float footY = ImGui::GetCursorScreenPos().y + 4.0f;
    if (state.toast.active) {
        ImU32 tCol = state.toast.isError ? kShdRed : (state.toast.isWarn ? kShdAmber : kShdGreen);
        dl->AddText(ImVec2(innerLeft, footY + 3.0f), tCol, state.toast.text.c_str());
    } else {
        dl->AddText(ImVec2(innerLeft, footY + 3.0f), kShdTextMuted,
                    "[O]/[ESC] 关闭  |  !buy fallback 经典回退  |  !in4 off 关闭桥接");
    }

    // Right-aligned live glass controls (clean spacing, exact vertical center)
    const float sliderW  = 112.0f;
    const float blurBtnW = 92.0f;
    const float ctrlH    = 24.0f;
    const float lblGap   = 10.0f;
    const char* alphaLbl = "透明度";
    const float alphaLblW = ImGui::CalcTextSize(alphaLbl).x;
    const float groupStart = innerRight - sliderW - lblGap - alphaLblW - 14.0f - blurBtnW;
    const float footCenterY = footY + ctrlH * 0.5f;

    ImGui::SetCursorScreenPos(ImVec2(groupStart, footY));
    const bool wasBlurOn = g_themePrefs.blurEnabled;
    const char* blurLbl = wasBlurOn ? "毛玻璃: 开" : "毛玻璃: 关";
    if (wasBlurOn) {
        ImGui::PushStyleColor(ImGuiCol_Button, kShdOrange);
        ImGui::PushStyleColor(ImGuiCol_Text, kShdTextDark);
    }
    if (ImGui::Button(blurLbl, ImVec2(blurBtnW, ctrlH))) {
        g_themePrefs.blurEnabled = !wasBlurOn;
    }
    if (wasBlurOn) ImGui::PopStyleColor(2);

    ImVec2 aSz = ImGui::CalcTextSize(alphaLbl);
    dl->AddText(ImVec2(groupStart + blurBtnW + 14.0f, std::floor(footCenterY - aSz.y * 0.5f)),
                kShdTextMuted, alphaLbl);
    ImGui::SetCursorScreenPos(ImVec2(innerRight - sliderW, footY));
    ImGui::SetNextItemWidth(sliderW);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 4.0f));
    ImGui::SliderFloat("##glass_alpha", &g_themePrefs.glassAlpha, 0.35f, 0.90f, "%.2f");
    ImGui::PopStyleVar();

    ImGui::End();
}

} // namespace in4
