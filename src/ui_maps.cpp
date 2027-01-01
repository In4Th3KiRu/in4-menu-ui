#include "ui_maps.h"
#include "in4_i18n_in4.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>

namespace in4 {

namespace {

int    g_mapCat = -1;
char   g_mapSearch[64] = "";
double g_mapCooldownUntil = 0.0;

bool ContainsCI(const std::string& hay, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    std::string h = hay;
    std::string q = needle;
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return h.find(q) != std::string::npos;
}

std::string CatLabel(const MapCatalog& cat, int id) {
    for (const auto& c : cat.categories) {
        if (c.id == id) return TranslateIn4Text(c.name, IsEnglishUi());
    }
    return UiTr("地图", "Map");
}

void SendMapCmd(AppState& state, double nowSec, SendCmdFn sendCmd, const std::string& sayText, const std::string& toastText, bool closeAfter = false, bool* requestClose = nullptr) {
    if (!sendCmd || nowSec < g_mapCooldownUntil) return;
    g_mapCooldownUntil = nowSec + 0.35;
    std::string cmd = "say " + sayText;
    sendCmd(cmd.c_str());

    state.toast.active = true;
    state.toast.isError = false;
    state.toast.isWarn = false;
    state.toast.text = toastText;
    state.toast.expireAt = nowSec + 3.0;
    if (closeAfter && requestClose) *requestClose = true;
}

} // namespace

bool RenderMapsPanel(const MapCatalog& catalog,
                     AppState& state,
                     double nowSec,
                     SendCmdFn sendCmd,
                     bool* requestClose,
                     unsigned int blurTexId) {
    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    if (!BeginShdGlassWindow("##in4_maps_terminal", blurTexId, wx, wy, ww, wh)) {
        ImGui::End();
        return false;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    char countBuf[48];
    if (IsEnglishUi()) {
        std::snprintf(countBuf, sizeof(countBuf), "%u maps available", static_cast<unsigned>(catalog.maps.size()));
    } else {
        std::snprintf(countBuf, sizeof(countBuf), "共 %u 张可提名地图", static_cast<unsigned>(catalog.maps.size()));
    }

    bool backClicked = DrawShdPanelHeader(dl, innerLeft, innerRight, ImGui::GetCursorScreenPos().y,
                                          "SHD // MAP NOMINATION POOL", UiTr("提名地图 (nom)", "Nominate Map (nom)"),
                                          true,
                                          countBuf, GlassCol(46, 204, 113, 0.90f), theme::kGreen, theme::kTextDark,
                                          UiTr("RTV 保持经典文字投票", "RTV keeps classic vote menu"), theme::kTextMuted,
                                          requestClose);

    // Quick action bar + search box on right
    const float barH = ShdS(28.0f);
    const float barY = ImGui::GetCursorScreenPos().y;
    const float barGap = ShdS(6.0f);
    if (ImGui::Button(UiTr("随机提名 (rnom)", "Random (rnom)"), ImVec2(ShdS(118.0f), barH))) {
        SendMapCmd(state, nowSec, sendCmd, "rnom", UiTr("已发送随机提名: rnom", "Sent random nom: rnom"));
    }
    ImGui::SameLine(0.0f, barGap);
    if (ImGui::Button(UiTr("取消提名 (unnom)", "Un-nom (unnom)"), ImVec2(ShdS(128.0f), barH))) {
        SendMapCmd(state, nowSec, sendCmd, "unnom", UiTr("已发送取消提名: unnom", "Sent cancel nom: unnom"));
    }
    ImGui::SameLine(0.0f, barGap);
    if (ImGui::Button(UiTr("已提名 (listnom)", "Listed (listnom)"), ImVec2(ShdS(122.0f), barH))) {
        SendMapCmd(state, nowSec, sendCmd, "listnom", UiTr("已查询当前提名列表: listnom", "Checked nominations: listnom"));
    }
    ImGui::SameLine(0.0f, barGap);
    ImGui::PushStyleColor(ImGuiCol_Button, GlassCol(255, 90, 82, 0.35f));
    if (ImGui::Button(UiTr("投票 (rtv)", "Vote (rtv)"), ImVec2(ShdS(88.0f), barH))) {
        SendMapCmd(state, nowSec, sendCmd, "rtv", UiTr("已发起投票: rtv", "Started vote: rtv"), true, requestClose);
    }
    ImGui::PopStyleColor();
    ImGui::SameLine(0.0f, barGap);
    if (ImGui::Button(UiTr("撤票 (unrtv)", "Unvote (unrtv)"), ImVec2(ShdS(100.0f), barH))) {
        SendMapCmd(state, nowSec, sendCmd, "unrtv", UiTr("已取消换图投票: unrtv", "Withdrew vote: unrtv"));
    }
    ImGui::SameLine(0.0f, barGap);
    if (ImGui::Button(UiTr("挂机 (!afk)", "AFK (!afk)"), ImVec2(ShdS(96.0f), barH))) {
        SendMapCmd(state, nowSec, sendCmd, "!afk", UiTr("已查询挂机状态: !afk", "Checked AFK status: !afk"));
    }

    const float searchW = ShdS(220.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerRight - searchW, barY));
    ImGui::SetNextItemWidth(searchW);
    ImGui::InputTextWithHint("##map_search", UiTr("搜索地图名（如 osprey / dy_ / fi_）...", "Search maps (osprey / dy_ / fi_)..."), g_mapSearch, sizeof(g_mapSearch));

    // Dynamic wrapping category underline tabs (supports arbitrary campaign categories)
    const float tabStartY = barY + barH + ShdS(6.0f);
    const float tabH = ShdS(28.0f);
    const float tabRowGap = ShdS(4.0f);
    float tabX = innerLeft;
    float tabY = tabStartY;

    auto DrawTab = [&](int catId, const char* label) {
        const bool active = (g_mapCat == catId);
        ImVec2 ts = ImGui::CalcTextSize(label);
        const float tw = ts.x + ShdS(20.0f);
        if (tabX > innerLeft && tabX + tw > innerRight) {
            tabX = innerLeft;
            tabY += tabH + tabRowGap;
        }
        ImGui::SetCursorScreenPos(ImVec2(tabX, tabY));
        ImGui::PushID(800 + catId + 2);
        bool clicked = ImGui::InvisibleButton("##mtab", ImVec2(tw, tabH));
        bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        if (active) {
            dl->AddRectFilled(ImVec2(tabX, tabY), ImVec2(tabX + tw, tabY + tabH), GlassCol(245, 130, 31, 0.14f));
            dl->AddLine(ImVec2(tabX, tabY + tabH - 1.0f), ImVec2(tabX + tw, tabY + tabH - 1.0f), theme::kOrange, std::max(2.0f, ShdS(2.0f)));
        } else if (hovered) {
            dl->AddRectFilled(ImVec2(tabX, tabY), ImVec2(tabX + tw, tabY + tabH), GlassCol(255, 255, 255, 0.06f));
        }
        dl->AddText(ImVec2(tabX + ShdS(10.0f), std::floor(tabY + (tabH - ts.y) * 0.5f)),
                    active ? theme::kOrange : (hovered ? theme::kTextMain : theme::kTextMuted), label);
        if (clicked) g_mapCat = catId;
        tabX += tw + ShdS(4.0f);
    };

    char allLbl[32];
    std::snprintf(allLbl, sizeof(allLbl), UiTr("全部 (%u)", "All (%u)"), static_cast<unsigned>(catalog.maps.size()));
    DrawTab(-1, allLbl);
    for (const auto& cat : catalog.categories) {
        int cnt = 0;
        for (const auto& m : catalog.maps) {
            if (m.cat == cat.id) ++cnt;
        }
        const std::string cname = TranslateIn4Text(cat.name, IsEnglishUi());
        char lbl[64];
        std::snprintf(lbl, sizeof(lbl), "%s (%d)", cname.c_str(), cnt);
        DrawTab(cat.id, lbl);
    }

    const float tabBottomY = tabY + tabH;
    dl->AddLine(ImVec2(innerLeft, tabBottomY), ImVec2(innerRight, tabBottomY), theme::kHairline, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(innerLeft, tabBottomY + ShdS(8.0f)));

    // 3-Column Scrollable Map Grid
    const float footerH = ShdS(38.0f);
    const float gridH = std::max(ShdS(160.0f), ImGui::GetContentRegionAvail().y - footerH);
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kHairline);
    ImGui::BeginChild("##map_grid", ImVec2(innerW, gridH), true);
    ImGui::PopStyleColor();

    ImDrawList* gdl = ImGui::GetWindowDrawList();
    const float gw = ImGui::GetContentRegionAvail().x;
    const int cols = 3;
    const float gap = ShdS(8.0f);
    const float cw = (gw - gap * (cols - 1)) / static_cast<float>(cols);
    const float ch = ShdS(46.0f);
    const float barW = std::max(3.0f, ShdS(3.0f));
    const char* nomBtnLbl = UiTr("提名", "Nom");
    const float btnW = std::max(ShdS(64.0f), ImGui::CalcTextSize(nomBtnLbl).x + ShdS(20.0f));
    const float btnH = ShdS(26.0f);

    int placed = 0;
    for (size_t i = 0; i < catalog.maps.size(); ++i) {
        const MapEntry& m = catalog.maps[i];
        if (g_mapCat >= 0 && m.cat != g_mapCat) continue;
        if (g_mapSearch[0] != '\0' && !ContainsCI(m.name, g_mapSearch)) continue;

        if (placed % cols != 0) ImGui::SameLine(0.0f, gap);
        ImGui::PushID(static_cast<int>(i));
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImVec2 pMax(p.x + cw, p.y + ch);

        bool hov = ImGui::IsMouseHoveringRect(p, pMax);
        ImU32 accent = (m.cat == 0) ? theme::kGreen : (m.cat == 9 ? theme::kAmber : (m.cat == 1 ? theme::kOrange : (m.cat == 2 ? IM_COL32(75, 165, 255, 255) : theme::kHairline)));
        gdl->AddRectFilled(p, pMax, hov ? GlassCol(245, 130, 31, 0.14f) : GlassCol(16, 20, 26, 0.24f));
        gdl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), hov ? theme::kOrange : accent);
        gdl->AddRect(p, pMax, hov ? theme::kOrange : theme::kHairline, 0.0f, 0, 1.0f);

        const std::string catLbl = CatLabel(catalog, m.cat);
        gdl->PushClipRect(ImVec2(p.x + ShdS(10.0f), p.y), ImVec2(pMax.x - btnW - ShdS(14.0f), pMax.y), true);
        gdl->AddText(ImVec2(p.x + ShdS(10.0f), p.y + ShdS(5.0f)), theme::kTextMain, m.name.c_str());
        gdl->AddText(ImVec2(p.x + ShdS(10.0f), p.y + ShdS(24.0f)), theme::kTextMuted, catLbl.c_str());
        gdl->PopClipRect();

        ImVec2 bMin(pMax.x - btnW - ShdS(8.0f), std::floor(p.y + (ch - btnH) * 0.5f));
        ImGui::SetCursorScreenPos(bMin);
        const bool bHov = ImGui::IsMouseHoveringRect(bMin, ImVec2(bMin.x + btnW, bMin.y + btnH));
        if (bHov) ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
        if (ImGui::Button(nomBtnLbl, ImVec2(btnW, btnH))) {
            SendMapCmd(state, nowSec, sendCmd, "nom " + m.name, std::string(UiTr("已提名地图: ", "Nominated: ")) + m.name);
        }
        if (bHov) ImGui::PopStyleColor();

        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(ImVec2(cw, ch));
        ImGui::PopID();
        ++placed;
    }

    if (placed == 0) {
        ImGui::TextColored(ImColor(theme::kTextMuted).Value,
                           UiTr("没有找到匹配 “%s” 的地图，请换个关键词试试。", "No maps matched \"%s\". Try another keyword."),
                           g_mapSearch);
    }

    ImGui::EndChild();

    const float footY = ImGui::GetCursorScreenPos().y + ShdS(6.0f);
    DrawShdPanelFooter(dl, innerLeft, innerRight, footY, state, nowSec,
                       UiTr("[O]/[ESC] 关闭  |  点击任意地图直接发送 nom 提名  |  支持英文关键词实时过滤",
                            "[O]/[ESC] Close  |  Click any map to nominate via nom  |  Live keyword filter"));
    ImGui::End();
    return backClicked;
}

} // namespace in4
