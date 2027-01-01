#include "ui_universal.h"
#include "in4_cmd_guard.h"
#include "in4_i18n.h"
#include "in4_net.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace in4 {

namespace {

constexpr ImU32 kCyan = IM_COL32(75, 165, 255, 255); // #4BA5FF

std::string g_activePage = "home";
std::string g_confirmItemId;
double      g_confirmUntil = 0.0;
double      g_cmdCooldownUntil = 0.0;
char        g_searchBuf[96] = {};
std::string g_selectedMapCat;
std::map<std::string, std::string> g_inputBuffers;
std::map<std::string, bool>        g_localToggles;

ImU32 AccentToCol(UniversalAccent a) noexcept {
    switch (a) {
        case UniversalAccent::Amber:  return theme::kAmber;
        case UniversalAccent::Green:  return theme::kGreen;
        case UniversalAccent::Red:    return theme::kRed;
        case UniversalAccent::Cyan:   return kCyan;
        case UniversalAccent::Muted:  return theme::kHairline;
        case UniversalAccent::Orange:
        default:                      return theme::kOrange;
    }
}

std::string ToLowerStr(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

std::string ResolveDisplayText(std::string_view raw, const std::map<std::string, std::string>& vars) {
    const bool en = IsEnglishUi();
    std::string loc = LocalizeUniversalText(raw, en);
    std::string exp = ExpandUniversalVars(loc, vars);
    if (en) {
        std::string post = LocalizeUniversalText(exp, true);
        if (post != exp) return post;
    }
    return exp;
}

bool MatchesSearch(const UniversalItem& it, const std::string& lowerNeedle) {
    if (lowerNeedle.empty()) return true;
    const bool en = IsEnglishUi();
    if (ToLowerStr(it.label).find(lowerNeedle) != std::string::npos) return true;
    if (ToLowerStr(it.sub).find(lowerNeedle) != std::string::npos)   return true;
    if (ToLowerStr(it.extra).find(lowerNeedle) != std::string::npos) return true;
    if (ToLowerStr(it.cmd).find(lowerNeedle) != std::string::npos)   return true;
    if (en) {
        if (ToLowerStr(LocalizeUniversalText(it.label, true)).find(lowerNeedle) != std::string::npos) return true;
        if (ToLowerStr(LocalizeUniversalText(it.sub, true)).find(lowerNeedle) != std::string::npos)   return true;
        if (ToLowerStr(LocalizeUniversalText(it.extra, true)).find(lowerNeedle) != std::string::npos) return true;
    }
    return false;
}

std::string TruncateUtf8ToWidth(const std::string& text, float maxW, bool* outTruncated = nullptr) {
    if (outTruncated) *outTruncated = false;
    if (maxW <= 4.0f || text.empty()) return "";
    if (!ImGui::GetFont()) return text;
    if (ImGui::CalcTextSize(text.c_str()).x <= maxW) return text;
    if (outTruncated) *outTruncated = true;

    const char* ellipsis = "...";
    if (ImGui::CalcTextSize(ellipsis).x >= maxW) return "...";

    size_t len = text.size();
    while (len > 0) {
        --len;
        while (len > 0 && (static_cast<unsigned char>(text[len]) & 0xC0u) == 0x80u) {
            --len;
        }
        std::string candidate = text.substr(0, len) + ellipsis;
        if (ImGui::CalcTextSize(candidate.c_str()).x <= maxW) {
            return candidate;
        }
    }
    return "...";
}

void RenderCardTooltip(const std::string& title, const std::string& sub, const std::string& cmdHint) {
    if (title.empty() && sub.empty() && cmdHint.empty()) return;
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(14, 18, 24, 242));
    ImGui::PushStyleColor(ImGuiCol_Border, theme::kOrange);
    if (ImGui::BeginTooltip()) {
        ImGui::PushTextWrapPos(std::max(ShdS(160.0f), ShdS(340.0f)));
        if (!title.empty()) {
            ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", title.c_str());
        }
        if (!sub.empty()) {
            ImGui::TextColored(ImColor(theme::kTextMain).Value, "%s", sub.c_str());
        }
        if (!cmdHint.empty()) {
            ImGui::TextColored(ImColor(theme::kTextMuted).Value, "%s", cmdHint.c_str());
        }
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    ImGui::PopStyleColor(2);
}

void PushToast(AppState& state, double nowSec, const std::string& text, bool isError, bool isWarn = false) {
    state.toast.active = true;
    state.toast.isError = isError;
    state.toast.isWarn = isWarn;
    state.toast.text = text;
    state.toast.expireAt = nowSec + 3.0;
}

void ExecuteGuardedCmd(AppState& state,
                       double nowSec,
                       SendCmdFn sendCmd,
                       const std::string& rawCmd,
                       const std::string& toastLabel,
                       bool closeAfter,
                       bool* requestClose,
                       int* blockedCmdCounter) {
    if (!sendCmd || nowSec < g_cmdCooldownUntil) return;
    CmdGuardResult res = ValidateUniversalCommand(rawCmd);
    if (!res.allowed) {
        if (blockedCmdCounter) ++(*blockedCmdCounter);
        PushToast(state, nowSec, UiTr("安全白名单已拦截不允许的客户端命令", "Blocked by client command whitelist"), true);
        return;
    }
    g_cmdCooldownUntil = nowSec + 0.25;
    sendCmd(res.sanitizedCmd.c_str());
    PushToast(state, nowSec, std::string(UiTr("已执行: ", "Executed: ")) + toastLabel, false);
    if (closeAfter && requestClose) *requestClose = true;
}

bool IsToggleOn(const UniversalItem& it, const AppState& state) {
    if (!it.extra.empty()) {
        auto vit = state.umenu.vars.find(it.extra);
        if (vit != state.umenu.vars.end()) {
            std::string lo = ToLowerStr(vit->second);
            return lo == "1" || lo == "on" || lo == "true" || lo == "yes" || lo == "开";
        }
    }
    auto lit = g_localToggles.find(it.id);
    return (lit != g_localToggles.end()) ? lit->second : false;
}

void RenderSyncProgress(AppState& state, float innerW, SendCmdFn sendCmd) {
    const auto& tr = state.umenu.transfer;
    const float pct = (tr.totalChunks > 0)
        ? std::clamp(static_cast<float>(tr.receivedCount) / static_cast<float>(tr.totalChunks), 0.0f, 1.0f)
        : 0.0f;
    char msg[128];
    std::snprintf(msg, sizeof(msg),
                  UiTr("正在同步服务端菜单: %d / %d 分片 (%.0f%%)", "Syncing server menu: %d / %d chunks (%.0f%%)"),
                  tr.receivedCount, tr.totalChunks, pct * 100.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float boxH = ShdS(64.0f);
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 pMax(p.x + innerW, p.y + boxH);
    dl->AddRectFilled(p, pMax, GlassCol(16, 20, 26, 0.36f));
    dl->AddRect(p, pMax, theme::kAmber, 0.0f, 0, 1.0f);
    dl->AddText(ImVec2(p.x + ShdS(14.0f), p.y + ShdS(10.0f)), theme::kAmber, msg);

    const float barX = p.x + ShdS(14.0f);
    const float barY = p.y + ShdS(36.0f);
    const float barW = std::max(ShdS(120.0f), innerW - ShdS(156.0f));
    const float barH = ShdS(14.0f);
    dl->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW, barY + barH), GlassCol(32, 38, 48, 0.85f));
    if (pct > 0.0f) {
        dl->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW * pct, barY + barH), theme::kOrange);
    }
    dl->AddRect(ImVec2(barX, barY), ImVec2(barX + barW, barY + barH), theme::kHairline);

    ImGui::SetCursorScreenPos(ImVec2(pMax.x - ShdS(122.0f), p.y + ShdS(22.0f)));
    if (ImGui::Button(UiTr("重新拉取##um_repull", "Re-pull##um_repull"), ImVec2(ShdS(108.0f), ShdS(28.0f)))) {
        if (sendCmd) {
            const std::string pullCmd = EncodeUcmdPull(tr.hashHex, 0);
            if (!pullCmd.empty()) sendCmd(pullCmd.c_str());
        }
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, pMax.y + ShdS(8.0f)));
}

void RenderHomeGrid(const UniversalMenu& menu,
                    const AppState& state,
                    float innerW,
                    float bodyH) {
    std::vector<const UniversalPage*> orderedPages;
    orderedPages.reserve(menu.pages.size());
    for (const auto& pg : menu.pages) {
        if (!pg.adminOnly) orderedPages.push_back(&pg);
    }
    if (state.IsAdmin()) {
        for (const auto& pg : menu.pages) {
            if (pg.adminOnly) orderedPages.push_back(&pg);
        }
    }
    const int visibleCount = static_cast<int>(orderedPages.size());

    ImGui::BeginChild("##um_home_grid", ImVec2(innerW, bodyH), false);
    if (visibleCount == 0) {
        ImGui::TextColored(ImColor(theme::kTextMuted).Value, "%s", UiTr("当前无可用菜单页面。", "No menu pages available."));
        ImGui::EndChild();
        return;
    }

    const float gridW = ImGui::GetContentRegionAvail().x;
    const float gap = ShdS(12.0f);
    const int cols = std::clamp(menu.homeCols, 1, 3);
    const int rows = std::max(1, (visibleCount + cols - 1) / cols);
    const float cardW = std::floor((gridW - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols));
    const float fitCardH = std::floor((bodyH - gap * static_cast<float>(rows - 1) - ShdS(4.0f)) / static_cast<float>(rows));
    const float cardH = std::clamp(fitCardH, ShdS(102.0f), ShdS(152.0f));
    const float padTop = std::max(ShdS(10.0f), std::floor((cardH - ShdS(90.0f)) * 0.5f));
    const float padLeft = ShdS(16.0f);
    const float barW = std::max(3.0f, ShdS(4.0f));

    ImDrawList* dl = ImGui::GetWindowDrawList();
    int placed = 0;
    for (const UniversalPage* pgPtr : orderedPages) {
        const UniversalPage& pg = *pgPtr;
        if (placed % cols != 0) ImGui::SameLine(0.0f, gap);
        ImGui::PushID(pg.id.c_str());

        ImVec2 cp = ImGui::GetCursorScreenPos();
        ImVec2 cMax(cp.x + cardW, cp.y + cardH);
        bool clicked = ImGui::InvisibleButton("##upcard", ImVec2(cardW, cardH));
        bool hovered = ImGui::IsItemHovered();

        ImU32 accent = AccentToCol(pg.accent);
        ImU32 bg = hovered ? GlassCol(245, 130, 31, 0.16f) : GlassCol(245, 130, 31, 0.06f);
        ImU32 bdr = hovered ? accent : IM_COL32(245, 130, 31, 165);
        dl->AddRectFilled(cp, cMax, bg);
        dl->AddRectFilled(cp, ImVec2(cp.x + barW, cMax.y), accent);
        dl->AddRect(cp, cMax, bdr, 0.0f, 0, hovered ? std::max(1.5f, ShdS(1.5f)) : 1.0f);

        std::string kicker = ResolveDisplayText(pg.kicker, state.umenu.vars);
        std::string title  = ResolveDisplayText(pg.title, state.umenu.vars);
        std::string desc   = ResolveDisplayText(pg.desc, state.umenu.vars);
        std::string hint   = ResolveDisplayText(pg.cmdHint, state.umenu.vars);

        const char* badgeTxt = pg.adminOnly ? "ADMIN" : UiTr("进入", "Open");
        float bw = CalcPillWidth(badgeTxt);
        const float fullTextW = std::max(ShdS(40.0f), cardW - padLeft - ShdS(14.0f));
        const float kickerMaxW = std::max(ShdS(40.0f), cardW - padLeft - bw - ShdS(20.0f));
        bool kickerTrunc = false, titleTrunc = false, descTrunc = false, hintTrunc = false;
        const std::string kickerDraw = TruncateUtf8ToWidth(kicker, kickerMaxW, &kickerTrunc);
        const std::string titleDraw  = TruncateUtf8ToWidth(title, fullTextW, &titleTrunc);
        const std::string descDraw   = TruncateUtf8ToWidth(desc, fullTextW, &descTrunc);
        const std::string hintDraw   = TruncateUtf8ToWidth(hint, fullTextW, &hintTrunc);

        dl->AddText(ImVec2(cp.x + padLeft, cp.y + padTop), accent, kickerDraw.c_str());
        DrawAlignedPill(dl, cMax.x - bw - ShdS(14.0f), cp.y + padTop + ShdS(10.0f), badgeTxt,
                        pg.adminOnly ? GlassCol(255, 90, 82, 0.22f) : GlassCol(46, 204, 113, 0.85f),
                        pg.adminOnly ? theme::kRed : theme::kGreen,
                        pg.adminOnly ? theme::kRed : theme::kTextDark);

        dl->AddText(ImVec2(cp.x + padLeft, cp.y + padTop + ShdS(24.0f)), theme::kTextMain, titleDraw.c_str());
        dl->AddText(ImVec2(cp.x + padLeft, cp.y + padTop + ShdS(48.0f)), theme::kTextMuted, descDraw.c_str());
        dl->AddText(ImVec2(cp.x + padLeft, cp.y + padTop + ShdS(70.0f)), theme::kAmber, hintDraw.c_str());

        if (hovered && (kickerTrunc || titleTrunc || descTrunc || hintTrunc)) {
            RenderCardTooltip(title, desc, hint);
        }

        if (clicked) {
            g_activePage = pg.id;
            g_confirmItemId.clear();
            g_selectedMapCat.clear();
            g_searchBuf[0] = '\0';
        }
        ImGui::PopID();
        ++placed;
    }
    ImGui::EndChild();
}

void RenderSubPage(const UniversalPage& pg,
                   AppState& state,
                   double nowSec,
                   SendCmdFn sendCmd,
                   bool* requestClose,
                   float innerW,
                   float bodyH,
                   int* blockedCmdCounter) {
    float topUsed = 0.0f;
    const bool showSearch = pg.searchable || pg.layout == UniversalLayout::Maps;
    if (showSearch) {
        ImGui::SetNextItemWidth(std::min(ShdS(340.0f), innerW * 0.48f));
        ImGui::InputTextWithHint("##um_search",
                                 UiTr("搜索标题、说明、指令或分类...", "Search title, desc, command or category..."),
                                 g_searchBuf, sizeof(g_searchBuf));
        ImGui::SameLine(0.0f, ShdS(8.0f));
        if (ImGui::Button(UiTr("清空##um_clr", "Clear##um_clr"), ImVec2(ShdS(64.0f), ShdS(28.0f)))) {
            g_searchBuf[0] = '\0';
        }
        topUsed += ShdS(36.0f);
    }

    // Dynamic wrapping category tabs for Maps layout.
    if (pg.layout == UniversalLayout::Maps) {
        std::vector<std::string> cats;
        for (const auto& s : pg.sections) {
            if (s.adminOnly && !state.IsAdmin()) continue;
            for (const auto& it : s.items) {
                if (it.AdminOnly() && !state.IsAdmin()) continue;
                if (!it.extra.empty() && std::find(cats.begin(), cats.end(), it.extra) == cats.end()) {
                    cats.push_back(it.extra);
                }
            }
        }
        if (!cats.empty()) {
            const float maxRowX = innerW;
            float rowX = 0.0f;
            auto drawTab = [&](const char* lbl, const std::string& val) {
                const float tw = std::max(ShdS(64.0f), ImGui::CalcTextSize(lbl).x + ShdS(20.0f));
                if (rowX > 0.0f && rowX + tw > maxRowX) {
                    rowX = 0.0f;
                    topUsed += ShdS(32.0f);
                } else if (rowX > 0.0f) {
                    ImGui::SameLine(0.0f, ShdS(6.0f));
                }
                const bool sel = (g_selectedMapCat == val);
                if (sel) {
                    ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange);
                    ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
                }
                if (ImGui::Button(lbl, ImVec2(tw, ShdS(26.0f)))) {
                    g_selectedMapCat = val;
                }
                if (sel) ImGui::PopStyleColor(2);
                rowX += tw + ShdS(6.0f);
            };
            drawTab(UiTr("全部", "All"), "");
            for (const auto& c : cats) {
                drawTab(c.c_str(), c);
            }
            topUsed += ShdS(34.0f);
        }
    }

    const std::string lowerNeedle = ToLowerStr(g_searchBuf);
    const float childH = std::max(ShdS(140.0f), bodyH - topUsed);
    ImGui::BeginChild("##um_page_body", ImVec2(innerW, childH), false);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float aw = ImGui::GetContentRegionAvail().x;

    std::vector<size_t> orderedSecIndices;
    orderedSecIndices.reserve(pg.sections.size());
    for (size_t si = 0; si < pg.sections.size(); ++si) {
        if (!pg.sections[si].adminOnly) orderedSecIndices.push_back(si);
    }
    if (state.IsAdmin()) {
        for (size_t si = 0; si < pg.sections.size(); ++si) {
            if (pg.sections[si].adminOnly) orderedSecIndices.push_back(si);
        }
    }

    for (size_t si : orderedSecIndices) {
        const auto& sec = pg.sections[si];

        std::vector<const UniversalItem*> visible;
        visible.reserve(sec.items.size());
        for (int pass = 0; pass < 2; ++pass) {
            const bool wantAdmin = (pass == 1);
            if (wantAdmin && !state.IsAdmin()) break;
            for (const auto& it : sec.items) {
                if (it.AdminOnly() != wantAdmin) continue;
                if (pg.layout == UniversalLayout::Maps && !g_selectedMapCat.empty() && it.extra != g_selectedMapCat) continue;
                if (!MatchesSearch(it, lowerNeedle)) continue;
                visible.push_back(&it);
            }
        }
        if (visible.empty()) continue;

        if (!sec.title.empty()) {
            const std::string secTitle = ResolveDisplayText(sec.title, state.umenu.vars);
            ImGui::TextColored(ImColor(theme::kAmber).Value, "%s", secTitle.c_str());
        }

        const int cols = (pg.layout == UniversalLayout::List) ? 1 : std::clamp(sec.cols, 1, 6);
        const float gap = ShdS(8.0f);
        const float cw = std::floor((aw - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols));
        const float barW = std::max(3.0f, ShdS(3.0f));

        auto itemHeight = [&](const UniversalItem& it) -> float {
            switch (it.kind) {
                case UniversalItemKind::Input: return ShdS(64.0f);
                case UniversalItemKind::Kpi:   return ShdS(62.0f);
                case UniversalItemKind::Text:  return ShdS(58.0f);
                case UniversalItemKind::Nav:   return ShdS(54.0f);
                default:
                    return (pg.layout == UniversalLayout::Maps) ? ShdS(46.0f) : ShdS(54.0f);
            }
        };

        const float baseX = ImGui::GetCursorScreenPos().x;
        float rowY = ImGui::GetCursorScreenPos().y;
        const size_t nVis = visible.size();

        for (size_t rowStart = 0; rowStart < nVis; rowStart += static_cast<size_t>(cols)) {
            const size_t rowEnd = std::min(nVis, rowStart + static_cast<size_t>(cols));
            float rowH = 0.0f;
            for (size_t idx = rowStart; idx < rowEnd; ++idx) {
                rowH = std::max(rowH, itemHeight(*visible[idx]));
            }

            for (size_t idx = rowStart; idx < rowEnd; ++idx) {
                const int col = static_cast<int>(idx - rowStart);
                const float cx = baseX + static_cast<float>(col) * (cw + gap);
                const ImVec2 p(cx, rowY);
                const ImVec2 pMax(cx + cw, rowY + rowH);
                const UniversalItem& it = *visible[idx];

                ImGui::PushID(static_cast<int>(si * 2048 + idx));
                ImGui::SetCursorScreenPos(p);

                const std::string labelExp = ResolveDisplayText(it.label, state.umenu.vars);
                const std::string subExp   = ResolveDisplayText(it.sub, state.umenu.vars);
                const ImU32 accent = AccentToCol(it.accent);
                const float textMaxW = std::max(ShdS(40.0f), cw - ShdS(22.0f));

                if (it.kind == UniversalItemKind::Text) {
                    bool titleTrunc = false, subTrunc = false;
                    const std::string labelDraw = TruncateUtf8ToWidth(labelExp, textMaxW, &titleTrunc);
                    const std::string subDraw   = TruncateUtf8ToWidth(subExp, textMaxW, &subTrunc);
                    dl->AddRectFilled(p, pMax, GlassCol(16, 20, 26, 0.24f));
                    dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), accent);
                    dl->AddRect(p, pMax, theme::kHairline);
                    dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + ShdS(8.0f)), theme::kTextMain, labelDraw.c_str());
                    dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + ShdS(30.0f)), theme::kTextMuted, subDraw.c_str());
                    if (ImGui::IsMouseHoveringRect(p, pMax) && (titleTrunc || subTrunc)) {
                        RenderCardTooltip(labelExp, subExp, "");
                    }
                } else if (it.kind == UniversalItemKind::Kpi) {
                    const std::string valExp = ResolveDisplayText(it.extra.empty() ? it.sub : it.extra, state.umenu.vars);
                    bool titleTrunc = false, valTrunc = false;
                    const std::string labelDraw = TruncateUtf8ToWidth(labelExp, textMaxW, &titleTrunc);
                    const std::string valDraw   = TruncateUtf8ToWidth(valExp, textMaxW, &valTrunc);
                    dl->AddRectFilled(p, pMax, GlassCol(16, 20, 26, 0.34f));
                    dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), accent);
                    dl->AddRect(p, pMax, theme::kHairline);
                    dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + ShdS(8.0f)), theme::kTextMuted, labelDraw.c_str());
                    dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + ShdS(31.0f)), accent, valDraw.c_str());
                    if (ImGui::IsMouseHoveringRect(p, pMax) && (titleTrunc || valTrunc)) {
                        RenderCardTooltip(labelExp, valExp, "");
                    }
                } else if (it.kind == UniversalItemKind::Input) {
                    const std::string labelDraw = TruncateUtf8ToWidth(labelExp, textMaxW);
                    dl->AddRectFilled(p, pMax, GlassCol(16, 20, 26, 0.28f));
                    dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), accent);
                    dl->AddRect(p, pMax, theme::kHairline);
                    dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + ShdS(6.0f)), theme::kTextMain, labelDraw.c_str());

                    std::string& bufStr = g_inputBuffers[it.id];
                    char buf[96] = {};
                    std::strncpy(buf, bufStr.c_str(), sizeof(buf) - 1);
                    const float ctrlY = p.y + rowH - ShdS(34.0f);
                    const float btnW = ShdS(62.0f);
                    ImGui::SetCursorScreenPos(ImVec2(p.x + ShdS(12.0f), ctrlY));
                    ImGui::SetNextItemWidth(std::max(ShdS(70.0f), cw - btnW - ShdS(30.0f)));
                    const std::string hintLoc = it.extra.empty()
                        ? std::string(UiTr("输入内容...", "Enter text..."))
                        : ResolveDisplayText(it.extra, state.umenu.vars);
                    const bool enterHit = ImGui::InputTextWithHint("##uinp", hintLoc.c_str(),
                                                                   buf, sizeof(buf), ImGuiInputTextFlags_EnterReturnsTrue);
                    bufStr = buf;
                    ImGui::SetCursorScreenPos(ImVec2(pMax.x - btnW - ShdS(10.0f), ctrlY));
                    const bool btnHit = ImGui::Button(UiTr("执行##usnd", "Run##usnd"), ImVec2(btnW, ShdS(26.0f)));
                    if (enterHit || btnHit) {
                        CmdGuardResult gres = BuildGuardedInputCommand(it.cmd, bufStr);
                        if (!gres.allowed) {
                            if (blockedCmdCounter) ++(*blockedCmdCounter);
                            PushToast(state, nowSec, UiTr("输入或命令被安全白名单拦截", "Input or command blocked by whitelist"), true);
                        } else if (sendCmd && nowSec >= g_cmdCooldownUntil) {
                            g_cmdCooldownUntil = nowSec + 0.25;
                            sendCmd(gres.sanitizedCmd.c_str());
                            PushToast(state, nowSec, std::string(UiTr("已执行: ", "Executed: ")) + labelExp, false);
                            bufStr.clear();
                            if (it.CloseAfter() && requestClose) *requestClose = true;
                        }
                    }
                    if (ImGui::IsMouseHoveringRect(p, pMax) && !ImGui::IsAnyItemActive() && !subExp.empty()) {
                        RenderCardTooltip(labelExp, subExp, it.cmd.empty() ? "" : (std::string(UiTr("参数指令: ", "Param cmd: ")) + it.cmd));
                    }
                } else if (it.kind == UniversalItemKind::Nav) {
                    bool clicked = ImGui::InvisibleButton("##unav", ImVec2(cw, rowH));
                    bool hovered = ImGui::IsItemHovered();
                    bool titleTrunc = false, subTrunc = false;
                    const std::string labelDraw = TruncateUtf8ToWidth(labelExp, textMaxW, &titleTrunc);
                    const std::string subDraw   = TruncateUtf8ToWidth(subExp, textMaxW, &subTrunc);
                    dl->AddRectFilled(p, pMax, hovered ? GlassCol(245, 130, 31, 0.16f) : GlassCol(16, 20, 26, 0.26f));
                    dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), accent);
                    dl->AddRect(p, pMax, hovered ? accent : theme::kHairline);
                    dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + ShdS(8.0f)), hovered ? theme::kAmber : theme::kTextMain, labelDraw.c_str());
                    dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + ShdS(29.0f)), theme::kTextMuted, subDraw.c_str());
                    if (hovered && (titleTrunc || subTrunc)) {
                        RenderCardTooltip(labelExp, subExp, "");
                    }
                    if (clicked && !it.extra.empty()) {
                        g_activePage = it.extra;
                        g_confirmItemId.clear();
                    }
                } else {
                    // Cmd, Confirm, Toggle, Map — validate static command against whitelist.
                    const CmdGuardResult check = ValidateUniversalCommand(it.cmd);
                    const bool blocked = !check.allowed;
                    const bool isArmed = (it.kind == UniversalItemKind::Confirm && g_confirmItemId == it.id && nowSec < g_confirmUntil);
                    const bool isOn = (it.kind == UniversalItemKind::Toggle) ? IsToggleOn(it, state) : false;

                    if (blocked) ImGui::BeginDisabled();
                    bool clicked = ImGui::InvisibleButton("##uact", ImVec2(cw, rowH));
                    bool hovered = !blocked && ImGui::IsItemHovered();
                    if (blocked) ImGui::EndDisabled();

                    ImU32 bg = blocked
                        ? GlassCol(40, 20, 20, 0.28f)
                        : (isArmed ? GlassCol(255, 90, 82, 0.24f)
                                   : (hovered ? GlassCol(245, 130, 31, 0.16f) : GlassCol(16, 20, 26, 0.26f)));
                    ImU32 bdr = blocked ? theme::kRed : (isArmed ? theme::kRed : (hovered ? accent : theme::kHairline));

                    float pillReserve = 0.0f;
                    const char* pillTxt = nullptr;
                    if (blocked) {
                        pillTxt = UiTr("[已拦截]", "[Blocked]");
                        pillReserve = CalcPillWidth(pillTxt) + ShdS(14.0f);
                    } else if (it.kind == UniversalItemKind::Toggle) {
                        pillTxt = isOn ? UiTr("开", "ON") : UiTr("关", "OFF");
                        pillReserve = CalcPillWidth(pillTxt) + ShdS(14.0f);
                    }

                    const std::string titleTxt = isArmed ? UiTr("再次点击确认 (5s)", "Click again (5s)") : labelExp;
                    bool titleTrunc = false, subTrunc = false;
                    const std::string titleDraw = TruncateUtf8ToWidth(titleTxt, std::max(ShdS(40.0f), textMaxW - pillReserve), &titleTrunc);
                    const std::string subSource = (pg.layout != UniversalLayout::Maps) ? subExp : ResolveDisplayText(it.extra, state.umenu.vars);
                    const std::string subDraw   = TruncateUtf8ToWidth(subSource, textMaxW, &subTrunc);

                    dl->AddRectFilled(p, pMax, bg);
                    dl->AddRectFilled(p, ImVec2(p.x + barW, pMax.y), blocked ? theme::kRed : (isOn ? theme::kGreen : accent));
                    dl->AddRect(p, pMax, bdr, 0.0f, 0, (hovered || isArmed) ? std::max(1.2f, ShdS(1.2f)) : 1.0f);

                    dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + (pg.layout == UniversalLayout::Maps ? ShdS(6.0f) : ShdS(8.0f))),
                                blocked ? theme::kTextMuted : (isArmed ? theme::kRed : (hovered ? theme::kAmber : theme::kTextMain)),
                                titleDraw.c_str());
                    if (!subDraw.empty()) {
                        dl->AddText(ImVec2(p.x + ShdS(12.0f), p.y + (pg.layout == UniversalLayout::Maps ? ShdS(24.0f) : ShdS(29.0f))),
                                    theme::kTextMuted, subDraw.c_str());
                    }

                    if (blocked) {
                        float bw = CalcPillWidth(pillTxt);
                        DrawAlignedPill(dl, pMax.x - bw - ShdS(8.0f), p.y + rowH * 0.5f, pillTxt,
                                        GlassCol(255, 90, 82, 0.18f), theme::kRed, theme::kRed);
                    } else if (it.kind == UniversalItemKind::Toggle) {
                        float bw = CalcPillWidth(pillTxt);
                        DrawAlignedPill(dl, pMax.x - bw - ShdS(8.0f), p.y + ShdS(16.0f), pillTxt,
                                        isOn ? GlassCol(46, 204, 113, 0.85f) : GlassCol(24, 30, 38, 0.65f),
                                        isOn ? theme::kGreen : theme::kHairline,
                                        isOn ? theme::kTextDark : theme::kTextMuted);
                    }

                    if (hovered && (titleTrunc || subTrunc)) {
                        RenderCardTooltip(labelExp, subSource, it.cmd.empty() ? "" : (std::string(UiTr("关联指令: ", "Command: ")) + it.cmd));
                    }

                    if (clicked && !blocked) {
                        if (it.kind == UniversalItemKind::Confirm && !isArmed) {
                            g_confirmItemId = it.id;
                            g_confirmUntil = nowSec + 5.0;
                            PushToast(state, nowSec, std::string(UiTr("请再次点击确认: ", "Click again to confirm: ")) + labelExp, false, true);
                        } else {
                            g_confirmItemId.clear();
                            if (it.kind == UniversalItemKind::Toggle) {
                                g_localToggles[it.id] = !isOn;
                            }
                            ExecuteGuardedCmd(state, nowSec, sendCmd, it.cmd, labelExp, it.CloseAfter(), requestClose, blockedCmdCounter);
                        }
                    }
                }

                ImGui::PopID();
            }

            rowY += rowH + gap;
            ImGui::SetCursorScreenPos(ImVec2(baseX, rowY));
        }
        ImGui::Dummy(ImVec2(aw, ShdS(6.0f)));
    }

    ImGui::EndChild();
}

} // namespace

void SetUniversalActivePage(const std::string& pageId) {
    g_activePage = pageId.empty() ? "home" : pageId;
    g_confirmItemId.clear();
    g_selectedMapCat.clear();
    g_searchBuf[0] = '\0';
}

void ResetUniversalUiSession() {
    g_activePage = "home";
    g_confirmItemId.clear();
    g_confirmUntil = 0.0;
    g_cmdCooldownUntil = 0.0;
    g_searchBuf[0] = '\0';
    g_selectedMapCat.clear();
    g_inputBuffers.clear();
    g_localToggles.clear();
}

bool RenderUniversalPanel(const UniversalMenu& fallbackMenu,
                          AppState& state,
                          double nowSec,
                          SendCmdFn sendCmd,
                          bool* requestClose,
                          unsigned int blurTexId,
                          bool allowBackToIn4Home,
                          int* blockedCmdCounter,
                          bool* showMenuTakeover,
                          bool* showMenuDirty) {
    float wx = 0.0f, wy = 0.0f, ww = 0.0f, wh = 0.0f;
    if (!BeginShdGlassWindow("##in4_universal_panel", blurTexId, wx, wy, ww, wh)) {
        ImGui::End();
        return false;
    }

    const bool useServerMenu = (state.connected && state.hasUmenuCap && state.umenu.ready);
    const UniversalMenu& menu = useServerMenu ? state.umenu.menu : fallbackMenu;

    const bool isHome = (g_activePage.empty() || g_activePage == "home");
    const UniversalPage* curPage = isHome ? nullptr : menu.FindPage(g_activePage);
    if (!isHome && (!curPage || (curPage->adminOnly && !state.IsAdmin()))) {
        g_activePage = "home";
        curPage = nullptr;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    const float innerLeft = wx + padX;
    const float innerRight = wx + ww - padX;
    const float innerW = innerRight - innerLeft;

    char pillBuf[96];
    ImU32 pillBg = GlassCol(245, 130, 31, 0.20f);
    ImU32 pillBdr = theme::kOrange;
    ImU32 pillCol = theme::kAmber;
    if (useServerMenu) {
        std::snprintf(pillBuf, sizeof(pillBuf), UiTr("通用菜单 v%d · %s", "Universal v%d · %s"),
                      state.umenu.menuVer,
                      state.umenu.fromCache ? UiTr("本地缓存", "Cached") : UiTr("已同步", "Synced"));
        pillBg  = GlassCol(46, 204, 113, 0.90f);
        pillBdr = theme::kGreen;
        pillCol = theme::kTextDark;
    } else if (state.connected && state.hasUmenuCap && state.umenu.transfer.inProgress) {
        std::snprintf(pillBuf, sizeof(pillBuf), UiTr("同步分片 %d/%d", "Syncing %d/%d"),
                      state.umenu.transfer.receivedCount, state.umenu.transfer.totalChunks);
    } else {
        std::snprintf(pillBuf, sizeof(pillBuf), "%s", UiTr("通用独立模式", "Standalone"));
    }

    std::string hdrTitle = curPage ? ResolveDisplayText(curPage->title, state.umenu.vars)
                                   : ResolveDisplayText(menu.title, state.umenu.vars);
    std::string hdrKicker = curPage ? ResolveDisplayText(curPage->kicker, state.umenu.vars)
                                    : ResolveDisplayText(menu.subtitle, state.umenu.vars);
    std::string rightBadge = ResolveDisplayText(menu.badge, state.umenu.vars);
    if (rightBadge.empty()) rightBadge = menu.serverId;

    bool backToIn4Home = false;
    bool extraClicked = false;
    const char* extraLbl = nullptr;
    if (isHome) {
        if (state.connected && state.hasUmenuCap) {
            extraLbl = UiTr("切回原版菜单", "Classic Menu");
        } else if (state.userOptedOut) {
            extraLbl = UiTr("启用服务端菜单", "Enable Server Menu");
        }
    }

    const bool showBackBtn = (curPage != nullptr) || allowBackToIn4Home;
    if (DrawShdPanelHeader(dl, innerLeft, innerRight, ImGui::GetCursorScreenPos().y,
                           hdrKicker.c_str(), hdrTitle.c_str(),
                           showBackBtn,
                           pillBuf, pillBg, pillBdr, pillCol,
                           rightBadge.c_str(), theme::kAmber,
                           requestClose,
                           "关闭 [O]",
                           extraLbl,
                           &extraClicked)) {
        if (curPage) {
            g_activePage = "home";
            g_confirmItemId.clear();
        } else if (allowBackToIn4Home) {
            backToIn4Home = true;
        }
    }

    if (extraClicked && sendCmd) {
        if (state.connected && state.hasUmenuCap) {
            state.userOptedOut = true;
            state.connected = false;
            const std::string cmd = EncodeHelloCmd(false, 2);
            sendCmd(cmd.c_str());
            if (requestClose) *requestClose = true;
        } else if (state.userOptedOut) {
            state.userOptedOut = false;
            const std::string cmd = EncodeHelloCmd(true, 2);
            sendCmd(cmd.c_str());
        }
    }

    // Optional ShowMenu takeover & refresh buttons on Universal Home bar.
    if (isHome) {
        if (state.connected && state.hasUmenuCap) {
            ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextMuted);
            ImGui::TextUnformatted(UiTr("点击卡片进入功能模块（所有命令均经过客户端安全白名单校验）：",
                                        "Select a module (all commands are verified by the client whitelist):"));
            ImGui::PopStyleColor();
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextMuted);
            ImGui::TextUnformatted(UiTr("通用独立模式：所有命令均经过客户端安全白名单校验，可在任意服务器使用。",
                                        "Standalone mode: command whitelist enabled, works on any Sven Co-op server."));
            ImGui::PopStyleColor();
        }
        float rightBtnX = innerW;
        if (state.connected && state.hasUmenuCap) {
            const float refW = ShdS(92.0f);
            rightBtnX -= refW;
            ImGui::SameLine(std::max(ShdS(20.0f), rightBtnX));
            if (ImGui::Button(UiTr("刷新菜单##um_sync", "Refresh##um_sync"), ImVec2(refW, ShdS(24.0f)))) {
                if (sendCmd) sendCmd(EncodeUcmdSync().c_str());
                PushToast(state, nowSec, UiTr("已请求重新同步服务端菜单", "Requested server menu resync"), false);
            }
            rightBtnX -= ShdS(8.0f);
        }
        if (showMenuTakeover) {
            const bool smOn = *showMenuTakeover;
            const char* smLbl = smOn ? UiTr("接管原版菜单: 开", "Legacy Menu: ON") : UiTr("接管原版菜单: 关", "Legacy Menu: OFF");
            const float smW = std::max(ShdS(126.0f), ImGui::CalcTextSize(smLbl).x + ShdS(18.0f));
            rightBtnX -= smW;
            ImGui::SameLine(std::max(ShdS(20.0f), rightBtnX));
            if (smOn) {
                ImGui::PushStyleColor(ImGuiCol_Button, theme::kOrange);
                ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDark);
            }
            if (ImGui::Button(smLbl, ImVec2(smW, ShdS(24.0f)))) {
                *showMenuTakeover = !smOn;
                if (showMenuDirty) *showMenuDirty = true;
                PushToast(state, nowSec,
                          *showMenuTakeover ? UiTr("已开启原版文字菜单视觉接管", "Legacy ShowMenu takeover enabled")
                                            : UiTr("已关闭原版文字菜单接管", "Legacy ShowMenu takeover disabled"),
                          false);
            }
            if (smOn) ImGui::PopStyleColor(2);
        }
    }

    if (state.connected && state.hasUmenuCap && !state.umenu.ready && state.umenu.transfer.inProgress) {
        RenderSyncProgress(state, innerW, sendCmd);
    }

    const float footerH = ShdS(40.0f);
    const float bodyH = std::max(ShdS(180.0f), ImGui::GetContentRegionAvail().y - footerH);
    if (curPage) {
        RenderSubPage(*curPage, state, nowSec, sendCmd, requestClose, innerW, bodyH, blockedCmdCounter);
    } else {
        RenderHomeGrid(menu, state, innerW, bodyH);
    }

    const float footY = ImGui::GetCursorScreenPos().y + ShdS(6.0f);
    DrawShdPanelFooter(dl, innerLeft, innerRight, footY, state, nowSec,
                       menu.footerHint.empty()
                           ? UiTr("[O]/[ESC] 关闭  |  通用安全白名单已启用", "[O]/[ESC] Close  |  Whitelist enabled")
                           : ResolveDisplayText(menu.footerHint, state.umenu.vars).c_str());
    ImGui::End();
    return backToIn4Home;
}

} // namespace in4
