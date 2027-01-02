#include "ui_buy.h"
#include "in4_i18n_in4.h"
#include "in4_net.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>

namespace in4 {

namespace {

int  g_activeCat = -1;
char g_searchBuf[64] = "";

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

bool ContainsCI(const std::string& hay, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    std::string h = hay;
    std::string q = needle;
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return h.find(q) != std::string::npos;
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
                     AppState& state,
                     double nowSec,
                     SendCmdFn sendCmd,
                     int itemIdx) {
    ImGui::PushID(widgetId);
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = ShdS(68.0f);
    ImVec2 sz(width, h);

    if (!enabled) ImGui::BeginDisabled();
    bool clicked = ImGui::InvisibleButton("##tile", sz);
    bool hovered = ImGui::IsItemHovered() && enabled;
    if (!enabled) ImGui::EndDisabled();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 pMax(p.x + sz.x, p.y + sz.y);

    ImU32 bg = hovered
        ? GlassCol(245, 130, 31, 0.14f)
        : (featured ? GlassCol(245, 130, 31, 0.08f) : GlassCol(16, 20, 26, 0.24f));
    ImU32 barCol = !enabled ? theme::kHairline : (featured ? theme::kOrange : theme::kAmber);
    ImU32 bdrCol = hovered ? theme::kOrange : (featured ? IM_COL32(245, 130, 31, 185) : theme::kHairline);
    const float barW = std::max(3.0f, ShdS(3.0f));
    const float tx = p.x + ShdS(12.0f);

    dl->AddRectFilled(p, pMax, bg);
    dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), barCol);
    dl->AddRect(p, pMax, bdrCol, 0.0f, 0, 1.0f);

    dl->AddText(ImVec2(tx, p.y + ShdS(8.0f)),  enabled ? barCol : theme::kTextMuted, badge);
    dl->AddText(ImVec2(tx, p.y + ShdS(26.0f)), enabled ? theme::kTextMain : theme::kTextMuted, title);
    dl->AddText(ImVec2(tx, p.y + ShdS(45.0f)), theme::kTextMuted, sub);

    if (clicked && enabled) {
        TriggerBuyAction(state, nowSec, sendCmd, itemIdx);
    }
    ImGui::PopID();
}

} // namespace

bool RenderBuyPanel(const ShopCatalog& catalog,
                    AppState& state,
                    double nowSec,
                    SendCmdFn sendCmd,
                    bool* requestClose,
                    unsigned int blurTexId) {
    if (state.pendingBuyLock && nowSec >= state.pendingLockUntil) {
        state.pendingBuyLock = false;
    }

    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    if (!BeginShdGlassWindow("##in4_buy_terminal", blurTexId, wx, wy, ww, wh)) {
        ImGui::End();
        return false;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    const bool en = IsEnglishUi();
    const char* pillTxt = !state.connected ? UiTr("等待握手 (.in4_hello 1)", "Awaiting Handshake")
        : (state.shopVerMismatch ? UiTr("图鉴版本不匹配", "Catalog Mismatch") : UiTr("桥接已连接 v6", "Bridge Connected v6"));
    ImU32 pillBg  = !state.connected ? GlassCol(245, 130, 31, 0.20f)
        : (state.shopVerMismatch ? GlassCol(255, 90, 82, 0.22f) : GlassCol(46, 204, 113, 0.90f));
    ImU32 pillBdr = !state.connected ? theme::kOrange : (state.shopVerMismatch ? theme::kRed : theme::kGreen);
    ImU32 pillCol = !state.connected ? theme::kAmber : (state.shopVerMismatch ? theme::kRed : theme::kTextDark);

    std::string rightTxt = state.buy.valid ? FormatMoney(state.buy.money) : "$---";
    if (state.buy.valid) {
        char apBuf[32];
        std::snprintf(apBuf, sizeof(apBuf), "AP %d  |  %s", state.buy.maxAp, rightTxt.c_str());
        rightTxt = state.buy.HasBounty() ? (std::string(UiTr("赏金8折  |  ", "20% Off  |  ")) + apBuf) : std::string(apBuf);
    }

    bool backClicked = DrawShdPanelHeader(dl, innerLeft, innerRight, ImGui::GetCursorScreenPos().y,
                                          "SHD // BLACK MESA ARMORY", UiTr("黑山商店", "Black Mesa Armory"),
                                          true,
                                          pillTxt, pillBg, pillBdr, pillCol,
                                          rightTxt.c_str(), theme::kAmber,
                                          requestClose);

    if (state.connected && state.buy.valid && !state.buy.IsAlive()) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::kRed);
        ImGui::TextUnformatted(UiTr("当前处于阵亡状态：复活后方可购买装备（可正常浏览筛选）。",
                                    "You are dead: respawn to purchase gear (browsing enabled)."));
        ImGui::PopStyleColor();
    }

    // ==================== Pinned Quick Actions ($3000 all & $10000 full preserved!) ====================
    const bool canTransact = state.connected && !state.shopVerMismatch && state.buy.valid && state.buy.IsAlive() && !state.pendingBuyLock;
    const ShopItem* itAll  = catalog.FindById("all");
    const ShopItem* itFull = catalog.FindById("full");
    const ShopItem* itLast = state.buy.HasLast() ? catalog.FindByIdx(state.buy.lastIdx) : nullptr;

    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float tileW = (innerW - gap * 3.0f) * 0.25f;

    {
        const int baseP = itAll ? itAll->price : 3000;
        const int finP  = state.buy.valid ? state.buy.FinalPrice(baseP) : baseP;
        const std::string sub = FormatMoney(finP) + UiTr(" · 含满弹/血/甲", " · Ammo/HP/AP");
        const bool ok = canTransact && itAll && state.buy.money >= finP;
        RenderQuickTile("qa_all", "SHD CORE PACK", UiTr("[高火力神装] 核心套装", "[Meta Pack] Core Loadout"), sub.c_str(),
                        true, tileW, ok, state, nowSec, sendCmd, itAll ? itAll->idx : 20);
    }
    ImGui::SameLine();
    {
        const int baseP = itFull ? itFull->price : 10000;
        const int finP  = state.buy.valid ? state.buy.FinalPrice(baseP) : baseP;
        const std::string sub = FormatMoney(finP) + UiTr(" · 27件全武器", " · All 27 Weapons");
        const bool ok = canTransact && itFull && state.buy.money >= finP;
        RenderQuickTile("qa_full", "ARSENAL COMPLETE", UiTr("[全图鉴满配] 全部武器", "[Full Arsenal] All Weapons"), sub.c_str(),
                        true, tileW, ok, state, nowSec, sendCmd, itFull ? itFull->idx : 21);
    }
    ImGui::SameLine();
    {
        const std::string sub = itLast ? TranslateIn4Text(itLast->name, en) : UiTr("暂无购买记录", "No previous buy");
        const bool ok = canTransact && itLast != nullptr;
        RenderQuickTile("qa_rebuy", "LAST LOADOUT", UiTr("一键重买 (!rebuy)", "Quick Rebuy (!rebuy)"), sub.c_str(),
                        false, tileW, ok, state, nowSec, sendCmd, kItemIdxRebuy);
    }
    ImGui::SameLine();
    {
        const bool ok = state.connected && !state.shopVerMismatch && !state.pendingBuyLock;
        RenderQuickTile("qa_rtd", "FREE FORTUNE", UiTr("幸运骰子 (!rtd)", "Roll Dice (!rtd)"), UiTr("免费 · 45s 冷却", "Free · 45s CD"),
                        false, tileW, ok, state, nowSec, sendCmd, kItemIdxRtd);
    }

    // ==================== Category Underline Tabs + Search ====================
    const float tabBarY = ImGui::GetCursorScreenPos().y + ShdS(4.0f);
    const float tabH = ShdS(30.0f);
    float tabX = innerLeft;

    auto DrawTab = [&](int catId, const char* label) {
        const bool active = (g_activeCat == catId);
        ImVec2 ts = ImGui::CalcTextSize(label);
        const float tw = ts.x + ShdS(24.0f);
        ImGui::SetCursorScreenPos(ImVec2(tabX, tabBarY));
        ImGui::PushID(catId + 100);
        bool clicked = ImGui::InvisibleButton("##tab", ImVec2(tw, tabH));
        bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();

        if (active) {
            dl->AddRectFilled(ImVec2(tabX, tabBarY), ImVec2(tabX + tw, tabBarY + tabH), GlassCol(245, 130, 31, 0.14f));
            dl->AddLine(ImVec2(tabX, tabBarY + tabH - 1.0f), ImVec2(tabX + tw, tabBarY + tabH - 1.0f), theme::kOrange, std::max(2.0f, ShdS(2.0f)));
        } else if (hovered) {
            dl->AddRectFilled(ImVec2(tabX, tabBarY), ImVec2(tabX + tw, tabBarY + tabH), GlassCol(255, 255, 255, 0.06f));
        }
        dl->AddText(ImVec2(tabX + ShdS(12.0f), std::floor(tabBarY + (tabH - ts.y) * 0.5f)),
                    active ? theme::kOrange : (hovered ? theme::kTextMain : theme::kTextMuted), label);
        if (clicked) g_activeCat = catId;
        tabX += tw + ShdS(2.0f);
    };

    DrawTab(-1, UiTr("全部 (48)", "All (48)"));
    DrawTab(0,  UiTr("主战 (9)", "Primary (9)"));
    DrawTab(1,  UiTr("重火力 (10)", "Heavy (10)"));
    DrawTab(2,  UiTr("补给 (9)", "Gear (9)"));
    DrawTab(3,  UiTr("CSO (17)", "CSO (17)"));
    DrawTab(4,  UiTr("INS2 (3)", "INS2 (3)"));

    const float searchW = ShdS(240.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerRight - searchW, tabBarY));
    ImGui::SetNextItemWidth(searchW);
    ImGui::InputTextWithHint("##search", UiTr("搜索武器 / id / 标签...", "Search weapon / id / tag..."), g_searchBuf, sizeof(g_searchBuf));

    dl->AddLine(ImVec2(innerLeft, tabBarY + tabH), ImVec2(innerRight, tabBarY + tabH), theme::kHairline, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerLeft, tabBarY + tabH + ShdS(8.0f)));

    // ==================== 2-Column Translucent Card Grid ====================
    const float footerH = ShdS(38.0f);
    const float gridH = std::max(ShdS(180.0f), ImGui::GetContentRegionAvail().y - footerH);
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##shop_grid", ImVec2(innerW, gridH), true);
    ImGui::PopStyleColor();

    const float gridInnerW = ImGui::GetContentRegionAvail().x;
    const float cardGap = ShdS(8.0f);
    const float cardW = (gridInnerW - cardGap) * 0.5f;
    const float cardH = ShdS(66.0f);
    const float barW = std::max(3.0f, ShdS(3.0f));
    const char* buyLbl = UiTr("购买", "Buy");
    const float btnW = std::max(ShdS(72.0f), ImGui::CalcTextSize(buyLbl).x + ShdS(24.0f));
    const float btnH = ShdS(28.0f);
    int col = 0;

    ImDrawList* cdl = ImGui::GetWindowDrawList();
    for (const auto& it : catalog.items) {
        if (g_activeCat >= 0 && it.cat != g_activeCat) continue;
        const std::string dispName = TranslateIn4Text(it.name, en);
        const std::string dispTag  = TranslateIn4Text(it.tag, en);
        const std::string dispAmmo = TranslateIn4Text(it.ammo, en);
        if (g_searchBuf[0] != '\0') {
            if (!ContainsCI(it.id, g_searchBuf)
                && !ContainsCI(it.name, g_searchBuf)
                && !ContainsCI(dispName, g_searchBuf)
                && !ContainsCI(it.tag, g_searchBuf)
                && !ContainsCI(dispTag, g_searchBuf)
                && !ContainsCI(it.ammo, g_searchBuf)
                && !ContainsCI(dispAmmo, g_searchBuf)) {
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
        ImU32 cardBg = hovered
            ? GlassCol(245, 130, 31, 0.13f)
            : (it.featured ? GlassCol(245, 130, 31, 0.07f) : GlassCol(16, 20, 26, 0.24f));
        ImU32 bdr = hovered ? theme::kOrange : (it.featured ? IM_COL32(245, 130, 31, 165) : theme::kHairline);
        ImU32 bar = it.featured ? theme::kOrange
            : (it.cat == 3 ? IM_COL32(255, 92, 92, 220)
            : (it.cat == 4 ? IM_COL32(72, 196, 255, 220)
            : (it.cat == 1 ? theme::kAmber : IM_COL32(130, 145, 165, 175))));

        cdl->AddRectFilled(cp, cMax, cardBg);
        cdl->AddRectFilled(cp, ImVec2(cp.x + barW, cMax.y), bar);
        cdl->AddRect(cp, cMax, bdr, 0.0f, 0, 1.0f);

        cdl->AddText(ImVec2(cp.x + ShdS(12.0f), cp.y + ShdS(10.0f)), theme::kTextMain, dispName.c_str());
        std::string meta = (dispTag.empty() ? "" : ("[" + dispTag + "]  ")) + dispAmmo;
        cdl->AddText(ImVec2(cp.x + ShdS(12.0f), cp.y + ShdS(35.0f)), theme::kTextMuted, meta.c_str());

        const std::string priceStr = FormatMoney(finP);
        ImVec2 ps = ImGui::CalcTextSize(priceStr.c_str());
        const bool hasDisc = state.buy.valid && state.buy.HasBounty();
        if (hasDisc) {
            std::string oldStr = FormatMoney(it.price);
            ImVec2 os = ImGui::CalcTextSize(oldStr.c_str());
            ImVec2 op(cMax.x - btnW - os.x - ShdS(18.0f), cp.y + ShdS(11.0f));
            cdl->AddText(op, theme::kTextMuted, oldStr.c_str());
            cdl->AddLine(ImVec2(op.x, op.y + os.y * 0.55f), ImVec2(op.x + os.x, op.y + os.y * 0.55f), theme::kTextMuted, 1.0f);
            cdl->AddText(ImVec2(cMax.x - btnW - ps.x - ShdS(18.0f), cp.y + ShdS(34.0f)),
                         affordable ? theme::kAmber : theme::kRed, priceStr.c_str());
        } else {
            cdl->AddText(ImVec2(cMax.x - btnW - ps.x - ShdS(18.0f), cp.y + std::floor((cardH - ps.y) * 0.5f)),
                         affordable ? theme::kAmber : theme::kRed, priceStr.c_str());
        }

        ImVec2 bMin(cMax.x - btnW - ShdS(10.0f), cp.y + std::floor((cardH - btnH) * 0.5f));
        ImVec2 bMax(bMin.x + btnW, bMin.y + btnH);
        ImGui::SetCursorScreenPos(bMin);
        if (!buyEnabled) ImGui::BeginDisabled();
        const bool pushedText = buyEnabled && ImGui::IsMouseHoveringRect(bMin, bMax);
        if (pushedText) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
        if (ImGui::Button(buyLbl, ImVec2(btnW, btnH))) {
            TriggerBuyAction(state, nowSec, sendCmd, it.idx);
        }
        if (pushedText) ImGui::PopStyleColor();
        if (!buyEnabled) ImGui::EndDisabled();

        ImGui::SetCursorScreenPos(cp);
        ImGui::Dummy(ImVec2(cardW, cardH));

        ImGui::PopID();
        col = 1 - col;
    }

    ImGui::EndChild();

    const float footY = ImGui::GetCursorScreenPos().y + ShdS(6.0f);
    DrawShdPanelFooter(dl, innerLeft, innerRight, footY, state, nowSec,
                       UiTr("[O]/[ESC] 关闭  |  !buy fallback 经典回退  |  !in4 off 关闭桥接",
                            "[O]/[ESC] Close  |  !buy fallback classic menu  |  !in4 off disable bridge"));
    ImGui::End();
    return backClicked;
}

} // namespace in4
