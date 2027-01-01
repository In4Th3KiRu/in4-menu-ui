#include "in4_umenu.h"
#include "in4_font.h"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace in4 {

namespace {

namespace fs = std::filesystem;

constexpr char kCacheHeaderPrefix[] = "IN4UMCACHE1|";
constexpr char kB64UrlAlphabet[]    = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

std::string SanitizeField(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '\t' || c == '\r' || c == '\n') out.push_back(' ');
        else out.push_back(c);
    }
    return out;
}

std::string_view Trim(std::string_view s) noexcept {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))  s.remove_suffix(1);
    return s;
}

std::string ToLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

std::vector<std::string_view> SplitChar(std::string_view s, char delim) {
    std::vector<std::string_view> parts;
    size_t start = 0;
    while (start <= s.size()) {
        size_t pos = s.find(delim, start);
        if (pos == std::string_view::npos) {
            parts.push_back(s.substr(start));
            break;
        }
        parts.push_back(s.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

bool ParseIntField(std::string_view s, int& out, int minVal, int maxVal) noexcept {
    s = Trim(s);
    if (s.empty() || s.size() > 10) return false;
    int v = 0;
    auto res = std::from_chars(s.data(), s.data() + s.size(), v);
    if (res.ec != std::errc{} || res.ptr != s.data() + s.size()) return false;
    if (v < minVal || v > maxVal) return false;
    out = v;
    return true;
}

UniversalAccent ParseAccent(std::string_view s) noexcept {
    std::string lo = ToLowerAscii(Trim(s));
    if (lo == "1" || lo == "amber")  return UniversalAccent::Amber;
    if (lo == "2" || lo == "green")  return UniversalAccent::Green;
    if (lo == "3" || lo == "red")    return UniversalAccent::Red;
    if (lo == "4" || lo == "cyan")   return UniversalAccent::Cyan;
    if (lo == "5" || lo == "muted" || lo == "gray") return UniversalAccent::Muted;
    return UniversalAccent::Orange;
}

UniversalLayout ParseLayout(std::string_view s) noexcept {
    std::string lo = ToLowerAscii(Trim(s));
    if (lo == "1" || lo == "list") return UniversalLayout::List;
    if (lo == "2" || lo == "maps") return UniversalLayout::Maps;
    return UniversalLayout::Grid;
}

UniversalItemKind ParseItemKind(std::string_view s) noexcept {
    std::string lo = ToLowerAscii(Trim(s));
    if (lo == "1" || lo == "confirm") return UniversalItemKind::Confirm;
    if (lo == "2" || lo == "toggle")  return UniversalItemKind::Toggle;
    if (lo == "3" || lo == "input")   return UniversalItemKind::Input;
    if (lo == "4" || lo == "nav")     return UniversalItemKind::Nav;
    if (lo == "5" || lo == "kpi")     return UniversalItemKind::Kpi;
    if (lo == "6" || lo == "text")    return UniversalItemKind::Text;
    if (lo == "7" || lo == "map")     return UniversalItemKind::Map;
    return UniversalItemKind::Cmd;
}

uint32_t ParseItemFlags(std::string_view s) noexcept {
    s = Trim(s);
    if (s.empty() || s == "0" || s == "-") return 0;
    int num = 0;
    if (ParseIntField(s, num, 0, 65535)) {
        return static_cast<uint32_t>(num);
    }
    uint32_t mask = 0;
    for (auto tok : SplitChar(s, ',')) {
        std::string lo = ToLowerAscii(Trim(tok));
        if (lo == "close") mask |= kUItemCloseAfter;
        else if (lo == "admin") mask |= kUItemAdminOnly;
        else if (lo == "act") mask |= kUItemServerAct;
    }
    return mask;
}

bool ParseBoolFlag(std::string_view s) noexcept {
    std::string lo = ToLowerAscii(Trim(s));
    return lo == "1" || lo == "true" || lo == "yes" || lo == "on";
}

int B64UrlDecodeChar(char c) noexcept {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return (c - 'a') + 26;
    if (c >= '0' && c <= '9') return (c - '0') + 52;
    if (c == '-') return 62;
    if (c == '_') return 63;
    return -1;
}

bool IsValidVarKey(std::string_view key) noexcept {
    if (key.empty() || key.size() > 24) return false;
    for (char c : key) {
        const bool ok = (c >= 'a' && c <= 'z')
                     || (c >= 'A' && c <= 'Z')
                     || (c >= '0' && c <= '9')
                     || c == '_';
        if (!ok) return false;
    }
    return true;
}

} // namespace

uint32_t Fnv1a32(std::string_view data) noexcept {
    uint32_t h = 2166136261u;
    for (char ch : data) {
        h ^= static_cast<uint32_t>(static_cast<unsigned char>(ch));
        h *= 16777619u;
    }
    return h;
}

std::string FormatHex8(uint32_t val) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%08x", val);
    return std::string(buf, 8);
}

bool IsValidHex8(std::string_view s) noexcept {
    if (s.size() != 8) return false;
    for (char c : s) {
        const bool ok = (c >= '0' && c <= '9')
                     || (c >= 'a' && c <= 'f')
                     || (c >= 'A' && c <= 'F');
        if (!ok) return false;
    }
    return true;
}

std::string Base64UrlEncode(std::string_view raw) {
    std::string out;
    out.reserve(((raw.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i + 3 <= raw.size()) {
        const uint32_t b0 = static_cast<unsigned char>(raw[i]);
        const uint32_t b1 = static_cast<unsigned char>(raw[i + 1]);
        const uint32_t b2 = static_cast<unsigned char>(raw[i + 2]);
        const uint32_t triple = (b0 << 16) | (b1 << 8) | b2;
        out.push_back(kB64UrlAlphabet[(triple >> 18) & 0x3Fu]);
        out.push_back(kB64UrlAlphabet[(triple >> 12) & 0x3Fu]);
        out.push_back(kB64UrlAlphabet[(triple >> 6)  & 0x3Fu]);
        out.push_back(kB64UrlAlphabet[ triple        & 0x3Fu]);
        i += 3;
    }
    const size_t rem = raw.size() - i;
    if (rem == 1) {
        const uint32_t b0 = static_cast<unsigned char>(raw[i]);
        out.push_back(kB64UrlAlphabet[(b0 >> 2) & 0x3Fu]);
        out.push_back(kB64UrlAlphabet[(b0 << 4) & 0x3Fu]);
    } else if (rem == 2) {
        const uint32_t b0 = static_cast<unsigned char>(raw[i]);
        const uint32_t b1 = static_cast<unsigned char>(raw[i + 1]);
        const uint32_t triple = (b0 << 16) | (b1 << 8);
        out.push_back(kB64UrlAlphabet[(triple >> 18) & 0x3Fu]);
        out.push_back(kB64UrlAlphabet[(triple >> 12) & 0x3Fu]);
        out.push_back(kB64UrlAlphabet[(triple >> 6)  & 0x3Fu]);
    }
    return out;
}

bool Base64UrlDecode(std::string_view b64, std::string& out) {
    out.clear();
    while (!b64.empty() && b64.back() == '=') b64.remove_suffix(1);
    if (b64.empty()) return true;
    if (b64.size() % 4 == 1) return false;

    out.reserve((b64.size() * 3) / 4);
    uint32_t acc = 0;
    int bits = 0;
    for (char c : b64) {
        const int v = B64UrlDecodeChar(c);
        if (v < 0) {
            out.clear();
            return false;
        }
        acc = (acc << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((acc >> bits) & 0xFFu));
        }
    }
    return true;
}

std::string SerializeUniversalManifest(const UniversalMenu& menu) {
    std::string out;
    out.reserve(1024);
    out += "M\t" + std::to_string(menu.schemaVer)
        + "\t" + SanitizeField(menu.serverId)
        + "\t" + SanitizeField(menu.title)
        + "\t" + SanitizeField(menu.subtitle)
        + "\t" + SanitizeField(menu.badge)
        + "\t" + SanitizeField(menu.footerHint)
        + "\t" + std::to_string(std::clamp(menu.homeCols, 1, 3))
        + "\n";

    for (const auto& p : menu.pages) {
        out += "P\t" + SanitizeField(p.id)
            + "\t" + SanitizeField(p.kicker)
            + "\t" + SanitizeField(p.title)
            + "\t" + SanitizeField(p.desc)
            + "\t" + SanitizeField(p.cmdHint)
            + "\t" + std::to_string(static_cast<int>(p.accent))
            + "\t" + (p.adminOnly ? "1" : "0")
            + "\t" + (p.searchable ? "1" : "0")
            + "\t" + std::to_string(std::clamp(p.cols, 1, 6))
            + "\t" + std::to_string(static_cast<int>(p.layout))
            + "\n";

        for (size_t si = 0; si < p.sections.size(); ++si) {
            const auto& sec = p.sections[si];
            out += "S\t" + SanitizeField(p.id)
                + "\t" + SanitizeField(sec.title)
                + "\t" + std::to_string(std::clamp(sec.cols, 1, 6))
                + "\t" + (sec.adminOnly ? "1" : "0")
                + "\n";

            for (const auto& it : sec.items) {
                out += "I\t" + SanitizeField(p.id)
                    + "\t" + std::to_string(si)
                    + "\t" + std::to_string(static_cast<int>(it.kind))
                    + "\t" + SanitizeField(it.id)
                    + "\t" + SanitizeField(it.label)
                    + "\t" + SanitizeField(it.sub)
                    + "\t" + SanitizeField(it.cmd)
                    + "\t" + std::to_string(it.flags)
                    + "\t" + std::to_string(static_cast<int>(it.accent))
                    + "\t" + SanitizeField(it.extra)
                    + "\n";
            }
        }
    }
    return out;
}

bool ParseUniversalManifest(std::string_view raw, UniversalMenu& out, std::string& err) {
    err.clear();
    if (raw.empty() || raw.size() > static_cast<size_t>(kUMaxRawBytes)) {
        err = "manifest size out of range";
        return false;
    }

    UniversalMenu parsed;
    bool hasMeta = false;
    size_t totalItems = 0;
    std::map<std::string, size_t> pageIndex;

    size_t start = 0;
    while (start < raw.size()) {
        size_t end = raw.find('\n', start);
        std::string_view line = (end == std::string_view::npos) ? raw.substr(start) : raw.substr(start, end - start);
        start = (end == std::string_view::npos) ? raw.size() : (end + 1);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.empty()) continue;

        const auto f = SplitChar(line, '\t');
        if (f.empty()) continue;
        const std::string_view tag = f[0];

        if (tag == "M") {
            if (f.size() < 8) { err = "malformed M line"; return false; }
            int ver = 0, homeCols = 2;
            if (!ParseIntField(f[1], ver, 1, 99)) { err = "invalid schema version"; return false; }
            if (!ParseIntField(f[7], homeCols, 1, 3)) homeCols = 2;
            parsed.schemaVer = ver;
            parsed.serverId = SanitizeServerId(f[2]);
            if (parsed.serverId.empty()) parsed.serverId = "universal";
            parsed.title = std::string(f[3]);
            parsed.subtitle = std::string(f[4]);
            parsed.badge = std::string(f[5]);
            parsed.footerHint = std::string(f[6]);
            parsed.homeCols = homeCols;
            hasMeta = true;
        } else if (tag == "P") {
            if (f.size() < 11) { err = "malformed P line"; return false; }
            if (parsed.pages.size() >= static_cast<size_t>(kUMaxPages)) {
                err = "too many pages";
                return false;
            }
            UniversalPage pg;
            pg.id = std::string(Trim(f[1]));
            if (pg.id.empty() || pageIndex.count(pg.id) != 0) {
                err = "duplicate or empty page id";
                return false;
            }
            pg.kicker = std::string(f[2]);
            pg.title = std::string(f[3]);
            pg.desc = std::string(f[4]);
            pg.cmdHint = std::string(f[5]);
            pg.accent = ParseAccent(f[6]);
            pg.adminOnly = ParseBoolFlag(f[7]);
            pg.searchable = ParseBoolFlag(f[8]);
            int cols = 4;
            if (!ParseIntField(f[9], cols, 1, 6)) cols = 4;
            pg.cols = cols;
            pg.layout = ParseLayout(f[10]);
            pageIndex[pg.id] = parsed.pages.size();
            parsed.pages.push_back(std::move(pg));
        } else if (tag == "S") {
            if (f.size() < 5) { err = "malformed S line"; return false; }
            auto pit = pageIndex.find(std::string(Trim(f[1])));
            if (pit == pageIndex.end()) { err = "section references unknown page"; return false; }
            UniversalPage& pg = parsed.pages[pit->second];
            if (pg.sections.size() >= static_cast<size_t>(kUMaxSectionsPerPage)) {
                err = "too many sections in page";
                return false;
            }
            UniversalSection sec;
            sec.title = std::string(f[2]);
            int cols = pg.cols;
            if (!ParseIntField(f[3], cols, 1, 6)) cols = pg.cols;
            sec.cols = cols;
            sec.adminOnly = ParseBoolFlag(f[4]);
            pg.sections.push_back(std::move(sec));
        } else if (tag == "I") {
            if (f.size() < 11) { err = "malformed I line"; return false; }
            if (totalItems >= static_cast<size_t>(kUMaxItems)) {
                err = "too many menu items";
                return false;
            }
            auto pit = pageIndex.find(std::string(Trim(f[1])));
            if (pit == pageIndex.end()) { err = "item references unknown page"; return false; }
            UniversalPage& pg = parsed.pages[pit->second];
            int secIdx = 0;
            if (!ParseIntField(f[2], secIdx, 0, kUMaxSectionsPerPage - 1)) {
                err = "invalid section index";
                return false;
            }
            if (secIdx >= static_cast<int>(pg.sections.size())) {
                err = "item section index out of range";
                return false;
            }
            UniversalItem it;
            it.kind = ParseItemKind(f[3]);
            it.id = std::string(f[4]);
            it.label = std::string(f[5]);
            it.sub = std::string(f[6]);
            it.cmd = std::string(f[7]);
            it.flags = ParseItemFlags(f[8]);
            it.accent = ParseAccent(f[9]);
            it.extra = std::string(f[10]);
            pg.sections[static_cast<size_t>(secIdx)].items.push_back(std::move(it));
            ++totalItems;
        }
    }

    if (!hasMeta) {
        err = "missing M header line";
        return false;
    }
    if (parsed.pages.empty()) {
        err = "manifest has no pages";
        return false;
    }
    out = std::move(parsed);
    return true;
}

bool ParseUniversalConfigIni(std::string_view iniText, UniversalMenu& out, std::string& err) {
    err.clear();
    UniversalMenu parsed;
    enum class SecType { None, Server, Page, Section };
    SecType curType = SecType::None;
    int curPageIdx = -1;
    int curSecIdx = -1;
    int autoItemSeq = 0;
    std::map<std::string, size_t> pageIndex;

    auto ensureSection = [&](int pIdx) -> int {
        if (pIdx < 0 || pIdx >= static_cast<int>(parsed.pages.size())) return -1;
        auto& pg = parsed.pages[static_cast<size_t>(pIdx)];
        if (pg.sections.empty()) {
            UniversalSection defSec;
            defSec.title = pg.title;
            defSec.cols = pg.cols;
            defSec.adminOnly = pg.adminOnly;
            pg.sections.push_back(std::move(defSec));
        }
        return static_cast<int>(pg.sections.size()) - 1;
    };

    size_t start = 0;
    while (start < iniText.size()) {
        size_t end = iniText.find('\n', start);
        std::string_view rawLine = (end == std::string_view::npos) ? iniText.substr(start) : iniText.substr(start, end - start);
        start = (end == std::string_view::npos) ? iniText.size() : (end + 1);
        std::string_view line = Trim(rawLine);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        if (line.front() == '[' && line.back() == ']') {
            std::string_view hdr = Trim(line.substr(1, line.size() - 2));
            std::string loHdr = ToLowerAscii(hdr);
            if (loHdr == "server") {
                curType = SecType::Server;
                curPageIdx = -1;
                curSecIdx = -1;
            } else if (loHdr.size() > 5 && loHdr.substr(0, 5) == "page:") {
                std::string pageId = std::string(Trim(hdr.substr(5)));
                if (pageId.empty() || parsed.pages.size() >= static_cast<size_t>(kUMaxPages)) continue;
                auto it = pageIndex.find(pageId);
                if (it == pageIndex.end()) {
                    UniversalPage pg;
                    pg.id = pageId;
                    pg.title = pageId;
                    pg.kicker = "UNIVERSAL";
                    pageIndex[pageId] = parsed.pages.size();
                    curPageIdx = static_cast<int>(parsed.pages.size());
                    parsed.pages.push_back(std::move(pg));
                } else {
                    curPageIdx = static_cast<int>(it->second);
                }
                curSecIdx = -1;
                curType = SecType::Page;
            } else if (loHdr.size() > 8 && loHdr.substr(0, 8) == "section:") {
                std::string_view rest = Trim(hdr.substr(8));
                size_t col = rest.find(':');
                std::string pageId = std::string(Trim(col == std::string_view::npos ? rest : rest.substr(0, col)));
                auto it = pageIndex.find(pageId);
                if (it == pageIndex.end()) {
                    curType = SecType::None;
                    continue;
                }
                curPageIdx = static_cast<int>(it->second);
                auto& pg = parsed.pages[static_cast<size_t>(curPageIdx)];
                if (pg.sections.size() >= static_cast<size_t>(kUMaxSectionsPerPage)) {
                    curType = SecType::None;
                    continue;
                }
                UniversalSection sec;
                sec.cols = pg.cols;
                sec.adminOnly = pg.adminOnly;
                curSecIdx = static_cast<int>(pg.sections.size());
                pg.sections.push_back(std::move(sec));
                curType = SecType::Section;
            } else {
                curType = SecType::None;
            }
            continue;
        }

        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        std::string key = ToLowerAscii(Trim(line.substr(0, eq)));
        std::string_view val = Trim(line.substr(eq + 1));

        if (curType == SecType::Server) {
            if (key == "server_id") {
                std::string sid = SanitizeServerId(val);
                if (!sid.empty()) parsed.serverId = std::move(sid);
            } else if (key == "title") parsed.title = SanitizeField(val);
            else if (key == "subtitle") parsed.subtitle = SanitizeField(val);
            else if (key == "badge") parsed.badge = SanitizeField(val);
            else if (key == "footer" || key == "footer_hint") parsed.footerHint = SanitizeField(val);
            else if (key == "home_cols") {
                int hc = 2;
                if (ParseIntField(val, hc, 1, 3)) parsed.homeCols = hc;
            } else if (key == "schema_ver") {
                int sv = kUMenuSchemaVer;
                if (ParseIntField(val, sv, 1, 99)) parsed.schemaVer = sv;
            } else if (key == "auto_presets" || key == "auto_maps" || key == "auto_maps_max"
                       || key == "map_cmd" || key == "chat_triggers" || key == "server_name") {
                // Server-side-only directive; safely ignored by client INI parser.
            }
        } else if (curType == SecType::Page && curPageIdx >= 0) {
            auto& pg = parsed.pages[static_cast<size_t>(curPageIdx)];
            if (key == "kicker") pg.kicker = SanitizeField(val);
            else if (key == "title") pg.title = SanitizeField(val);
            else if (key == "desc") pg.desc = SanitizeField(val);
            else if (key == "cmd_hint" || key == "hint") pg.cmdHint = SanitizeField(val);
            else if (key == "accent") pg.accent = ParseAccent(val);
            else if (key == "admin" || key == "admin_only") pg.adminOnly = ParseBoolFlag(val);
            else if (key == "require_plugin") { /* Server-side-only filter */ }
            else if (key == "searchable" || key == "search") pg.searchable = ParseBoolFlag(val);
            else if (key == "cols") {
                int c = 4;
                if (ParseIntField(val, c, 1, 6)) pg.cols = c;
            } else if (key == "layout") pg.layout = ParseLayout(val);
            else if (key == "item" && parsed.TotalItemCount() < static_cast<size_t>(kUMaxItems)) {
                const int sIdx = ensureSection(curPageIdx);
                if (sIdx >= 0) {
                    const auto f = SplitChar(val, '|');
                    if (f.size() >= 2) {
                        UniversalItem it;
                        it.id = "u" + std::to_string(++autoItemSeq);
                        it.kind = ParseItemKind(f[0]);
                        it.label = SanitizeField(Trim(f[1]));
                        if (f.size() >= 3) it.sub = SanitizeField(Trim(f[2]));
                        if (f.size() >= 4) it.cmd = SanitizeField(Trim(f[3]));
                        if (f.size() >= 5) it.flags = ParseItemFlags(f[4]);
                        if (f.size() >= 6) it.accent = ParseAccent(f[5]);
                        if (f.size() >= 7) it.extra = SanitizeField(Trim(f[6]));
                        pg.sections[static_cast<size_t>(sIdx)].items.push_back(std::move(it));
                    }
                }
            }
        } else if (curType == SecType::Section && curPageIdx >= 0 && curSecIdx >= 0) {
            auto& sec = parsed.pages[static_cast<size_t>(curPageIdx)].sections[static_cast<size_t>(curSecIdx)];
            if (key == "title") sec.title = SanitizeField(val);
            else if (key == "cols") {
                int c = 4;
                if (ParseIntField(val, c, 1, 6)) sec.cols = c;
            } else if (key == "admin" || key == "admin_only") sec.adminOnly = ParseBoolFlag(val);
            else if (key == "require_plugin") { /* Server-side-only filter */ }
            else if (key == "item" && parsed.TotalItemCount() < static_cast<size_t>(kUMaxItems)) {
                // item = kind|label|sub|cmd|flags|accent|extra
                const auto f = SplitChar(val, '|');
                if (f.size() >= 2) {
                    UniversalItem it;
                    it.id = "u" + std::to_string(++autoItemSeq);
                    it.kind = ParseItemKind(f[0]);
                    it.label = SanitizeField(Trim(f[1]));
                    if (f.size() >= 3) it.sub = SanitizeField(Trim(f[2]));
                    if (f.size() >= 4) it.cmd = SanitizeField(Trim(f[3]));
                    if (f.size() >= 5) it.flags = ParseItemFlags(f[4]);
                    if (f.size() >= 6) it.accent = ParseAccent(f[5]);
                    if (f.size() >= 7) it.extra = SanitizeField(Trim(f[6]));
                    sec.items.push_back(std::move(it));
                }
            }
        }
    }

    if (parsed.pages.empty()) {
        err = "config contains no [page:...] entries";
        return false;
    }
    out = std::move(parsed);
    return true;
}

bool LoadUniversalConfigIniFromFile(const std::string& path, UniversalMenu& out, std::string& err) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        err = "cannot open config file";
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return ParseUniversalConfigIni(oss.str(), out, err);
}

UniversalMenu BuildBuiltinFallbackMenu() {
    UniversalMenu m;
    m.schemaVer = kUMenuSchemaVer;
    m.serverId = "builtin_universal";
    m.title = "通用快捷菜单";
    m.subtitle = "SHD // UNIVERSAL FALLBACK";
    m.badge = "独立模式";
    m.footerHint = "[O]/[ESC] 关闭  |  通用安全白名单已启用";
    m.homeCols = 2;

    UniversalPage pQuick;
    pQuick.id = "quick";
    pQuick.kicker = "QUICK COMMANDS";
    pQuick.title = "通用快捷指令";
    pQuick.desc = "适用于任意 Sven Co-op 服务器的投票、提名与常用动作";
    pQuick.cmdHint = "rtv / nom / medic";
    pQuick.accent = UniversalAccent::Orange;
    pQuick.cols = 4;
    pQuick.layout = UniversalLayout::Grid;

    UniversalSection sVote;
    sVote.title = "MAP VOTE / 换图投票与提名";
    sVote.cols = 3;
    sVote.items.push_back({ UniversalItemKind::Cmd, "q_rtv", "发起换图 (rtv)", "向聊天框发送 rtv 投票", "say rtv", kUItemCloseAfter, UniversalAccent::Orange, "" });
    sVote.items.push_back({ UniversalItemKind::Cmd, "q_unrtv", "取消投票 (unrtv)", "撤回当前换图投票", "say unrtv", 0, UniversalAccent::Amber, "" });
    sVote.items.push_back({ UniversalItemKind::Input, "q_nom", "提名指定地图 (nom)", "输入地图名后发送提名", "say nom {input}", 0, UniversalAccent::Green, "输入地图名..." });
    pQuick.sections.push_back(std::move(sVote));

    UniversalSection sPlay;
    sPlay.title = "SURVIVAL & TEAM / 常用生存指令";
    sPlay.cols = 4;
    sPlay.items.push_back({ UniversalItemKind::Cmd, "q_medic", "呼救治疗 (medic)", "提示队友需要医疗支援", "medic", 0, UniversalAccent::Green, "" });
    sPlay.items.push_back({ UniversalItemKind::Cmd, "q_drop", "丢弃武器 (drop)", "丢下当前手持武器", "drop", 0, UniversalAccent::Amber, "" });
    sPlay.items.push_back({ UniversalItemKind::Cmd, "q_spec", "进入旁观 (spectate)", "切换到观察者视角", "spectate", kUItemCloseAfter, UniversalAccent::Cyan, "" });
    sPlay.items.push_back({ UniversalItemKind::Cmd, "q_vmenu", "原生投票 (votemenu)", "打开游戏原生投票菜单", "votemenu", kUItemCloseAfter, UniversalAccent::Muted, "" });
    sPlay.items.push_back({ UniversalItemKind::Confirm, "q_kill", "自杀重生 (kill)", "卡死时快速重生 (5s 确认)", "kill", kUItemCloseAfter, UniversalAccent::Red, "" });
    sPlay.items.push_back({ UniversalItemKind::Cmd, "q_score", "计分板 (showscores)", "显示当前对局计分板", "showscores", kUItemCloseAfter, UniversalAccent::Muted, "" });
    pQuick.sections.push_back(std::move(sPlay));

    UniversalPage pInfo;
    pInfo.id = "about";
    pInfo.kicker = "UNIVERSAL GUIDE";
    pInfo.title = "通用模式说明";
    pInfo.desc = "如何让你的服务器也拥有动态 O 键图形菜单";
    pInfo.cmdHint = "In4UniversalMenu.as";
    pInfo.accent = UniversalAccent::Cyan;
    pInfo.cols = 2;
    pInfo.layout = UniversalLayout::List;

    UniversalSection sInfo;
    sInfo.title = "HOW IT WORKS / 工作原理";
    sInfo.cols = 1;
    sInfo.items.push_back({ UniversalItemKind::Text, "info_1", "零配置即开即用", "当前服务器未下发菜单配置，已自动切换为内置通用快捷指令菜单；也可在 DLL 同目录放置 universal_menu.cfg 自定义本地菜单。", "", 0, UniversalAccent::Green, "" });
    sInfo.items.push_back({ UniversalItemKind::Text, "info_2", "服主接入动态菜单", "将仓库 server/In4UniversalMenu.as 与 in4_universal_menu.cfg 部署到服务端即可向所有装有 In4Ui.dll 的玩家自动同步菜单并本地缓存。", "", 0, UniversalAccent::Orange, "" });
    sInfo.items.push_back({ UniversalItemKind::Text, "info_3", "安全白名单保护", "客户端默认拒绝 quit / bind / exec / alias / connect / rcon 等危险命令，仅放行聊天、服务端点命令与安全基础动作。", "", 0, UniversalAccent::Cyan, "" });
    pInfo.sections.push_back(std::move(sInfo));

    m.pages.push_back(std::move(pQuick));
    m.pages.push_back(std::move(pInfo));
    return m;
}

UniversalMenu BuildBuiltinFallbackMenuEn() {
    UniversalMenu m;
    m.schemaVer = kUMenuSchemaVer;
    m.serverId = "builtin_universal";
    m.title = "Universal Quick Menu";
    m.subtitle = "SHD // UNIVERSAL FALLBACK";
    m.badge = "Standalone";
    m.footerHint = "[O]/[ESC] Close  |  Command whitelist active";
    m.homeCols = 2;

    UniversalPage pQuick;
    pQuick.id = "quick";
    pQuick.kicker = "QUICK COMMANDS";
    pQuick.title = "Quick Actions";
    pQuick.desc = "Vote, nominate maps, and trigger common actions on any Sven Co-op server";
    pQuick.cmdHint = "rtv / nom / medic";
    pQuick.accent = UniversalAccent::Orange;
    pQuick.cols = 4;
    pQuick.layout = UniversalLayout::Grid;

    UniversalSection sVote;
    sVote.title = "MAP VOTE & NOMINATION";
    sVote.cols = 3;
    sVote.items.push_back({ UniversalItemKind::Cmd, "q_rtv", "Rock The Vote (rtv)", "Send rtv in chat to start a map vote", "say rtv", kUItemCloseAfter, UniversalAccent::Orange, "" });
    sVote.items.push_back({ UniversalItemKind::Cmd, "q_unrtv", "Cancel Vote (unrtv)", "Withdraw your current map vote", "say unrtv", 0, UniversalAccent::Amber, "" });
    sVote.items.push_back({ UniversalItemKind::Input, "q_nom", "Nominate Map (nom)", "Enter a map name to nominate", "say nom {input}", 0, UniversalAccent::Green, "Map name..." });
    pQuick.sections.push_back(std::move(sVote));

    UniversalSection sPlay;
    sPlay.title = "SURVIVAL & TEAM";
    sPlay.cols = 4;
    sPlay.items.push_back({ UniversalItemKind::Cmd, "q_medic", "Call Medic (medic)", "Notify teammates you need healing", "medic", 0, UniversalAccent::Green, "" });
    sPlay.items.push_back({ UniversalItemKind::Cmd, "q_drop", "Drop Weapon (drop)", "Drop your current weapon", "drop", 0, UniversalAccent::Amber, "" });
    sPlay.items.push_back({ UniversalItemKind::Cmd, "q_spec", "Spectate (spectate)", "Switch to spectator camera", "spectate", kUItemCloseAfter, UniversalAccent::Cyan, "" });
    sPlay.items.push_back({ UniversalItemKind::Cmd, "q_vmenu", "Vote Menu (votemenu)", "Open the default game vote menu", "votemenu", kUItemCloseAfter, UniversalAccent::Muted, "" });
    sPlay.items.push_back({ UniversalItemKind::Confirm, "q_kill", "Respawn (kill)", "Respawn if stuck (5s confirm)", "kill", kUItemCloseAfter, UniversalAccent::Red, "" });
    sPlay.items.push_back({ UniversalItemKind::Cmd, "q_score", "Scoreboard (showscores)", "Show the current scoreboard", "showscores", kUItemCloseAfter, UniversalAccent::Muted, "" });
    pQuick.sections.push_back(std::move(sPlay));

    UniversalPage pInfo;
    pInfo.id = "about";
    pInfo.kicker = "UNIVERSAL GUIDE";
    pInfo.title = "About Universal Mode";
    pInfo.desc = "How to enable dynamic O-key menus on your own server";
    pInfo.cmdHint = "In4UniversalMenu.as";
    pInfo.accent = UniversalAccent::Cyan;
    pInfo.cols = 2;
    pInfo.layout = UniversalLayout::List;

    UniversalSection sInfo;
    sInfo.title = "HOW IT WORKS";
    sInfo.cols = 1;
    sInfo.items.push_back({ UniversalItemKind::Text, "info_1", "Zero-Config Standalone", "This server did not push a menu config, so the built-in quick menu is active. Place universal_menu.cfg beside the DLL for local customization.", "", 0, UniversalAccent::Green, "" });
    sInfo.items.push_back({ UniversalItemKind::Text, "info_2", "Server Integration", "Deploy server/In4UniversalMenu.as and in4_universal_menu.cfg on your server to sync custom menus and cache them locally for every In4Ui.dll player.", "", 0, UniversalAccent::Orange, "" });
    sInfo.items.push_back({ UniversalItemKind::Text, "info_3", "Command Whitelist", "Dangerous commands (quit / bind / exec / alias / connect / rcon) are blocked by default. Only chat, dot-commands, and safe zero-arg actions are allowed.", "", 0, UniversalAccent::Cyan, "" });
    pInfo.sections.push_back(std::move(sInfo));

    m.pages.push_back(std::move(pQuick));
    m.pages.push_back(std::move(pInfo));
    return m;
}

void UniversalTransferState::Reset() {
    inProgress = false;
    serverId.clear();
    hashHex.clear();
    rawBytes = 0;
    totalChunks = 0;
    menuVer = 0;
    flags = 0;
    chunks.clear();
    received.clear();
    receivedCount = 0;
}

void UniversalTransferState::BeginTransfer(std::string_view srvId, std::string_view hash, int bytes, int chunkCount, int ver, uint32_t flg) {
    Reset();
    inProgress = true;
    serverId = std::string(srvId);
    hashHex = ToLowerAscii(hash);
    rawBytes = bytes;
    totalChunks = chunkCount;
    menuVer = ver;
    flags = flg;
    chunks.resize(static_cast<size_t>(chunkCount));
    received.assign(static_cast<size_t>(chunkCount), 0);
}

bool UniversalTransferState::AcceptChunk(std::string_view hash, int idx, std::string_view b64) {
    if (!inProgress) return false;
    if (ToLowerAscii(hash) != hashHex) return false;
    if (idx < 0 || idx >= totalChunks) return false;
    const auto u = static_cast<size_t>(idx);
    if (received[u] == 0) {
        chunks[u] = std::string(b64);
        received[u] = 1;
        ++receivedCount;
    }
    return true;
}

bool UniversalTransferState::IsComplete() const noexcept {
    return inProgress && totalChunks > 0 && receivedCount >= totalChunks;
}

int UniversalTransferState::FindFirstMissingChunk() const noexcept {
    if (!inProgress) return -1;
    for (int i = 0; i < totalChunks; ++i) {
        if (received[static_cast<size_t>(i)] == 0) return i;
    }
    return -1;
}

bool UniversalTransferState::TryAssemble(UniversalMenu& outMenu, std::string& outRaw, std::string& err) const {
    outRaw.clear();
    if (!IsComplete()) {
        err = "transfer incomplete";
        return false;
    }
    std::string fullB64;
    for (const auto& c : chunks) fullB64 += c;
    std::string decoded;
    if (!Base64UrlDecode(fullB64, decoded)) {
        err = "base64url decode failed";
        return false;
    }
    if (static_cast<int>(decoded.size()) != rawBytes) {
        err = "decoded size mismatch";
        return false;
    }
    if (FormatHex8(Fnv1a32(decoded)) != hashHex) {
        err = "fnv1a hash mismatch";
        return false;
    }
    if (!ParseUniversalManifest(decoded, outMenu, err)) {
        return false;
    }
    outRaw = std::move(decoded);
    return true;
}

std::string SanitizeServerId(std::string_view raw) {
    if (raw.empty() || raw.size() > 32) return {};
    std::string out;
    out.reserve(raw.size());
    for (char c : raw) {
        const bool ok = (c >= 'a' && c <= 'z')
                     || (c >= 'A' && c <= 'Z')
                     || (c >= '0' && c <= '9')
                     || c == '_' || c == '-';
        if (!ok) return {};
        out.push_back(c);
    }
    return out;
}

bool SaveUniversalCache(const std::string& cacheDir,
                        const std::string& serverId,
                        const std::string& hashHex,
                        int menuVer,
                        uint32_t flags,
                        std::string_view rawManifest) {
    const std::string safeId = SanitizeServerId(serverId);
    if (cacheDir.empty() || safeId.empty() || !IsValidHex8(hashHex)) return false;
    if (rawManifest.empty() || rawManifest.size() > static_cast<size_t>(kUMaxRawBytes)) return false;

    const std::string lowHash = ToLowerAscii(hashHex);
    if (FormatHex8(Fnv1a32(rawManifest)) != lowHash) return false;

    std::error_code ec;
    fs::create_directories(cacheDir, ec);
    if (ec) return false;

    const fs::path target = fs::path(cacheDir) / (safeId + ".umenu");
    const fs::path tmp    = fs::path(cacheDir) / (safeId + ".umenu.tmp");

    {
        std::ofstream ofs(tmp, std::ios::trunc | std::ios::binary);
        if (!ofs.is_open()) return false;
        ofs << kCacheHeaderPrefix << lowHash << "|" << rawManifest.size() << "|" << menuVer << "|" << flags << "\n";
        ofs.write(rawManifest.data(), static_cast<std::streamsize>(rawManifest.size()));
        if (!ofs.good()) {
            ofs.close();
            fs::remove(tmp, ec);
            return false;
        }
    }

    fs::remove(target, ec);
    ec.clear();
    fs::rename(tmp, target, ec);
    if (ec) {
        fs::remove(tmp, ec);
        return false;
    }

    // Prune oldest cache entries if count exceeds kUMaxCacheFiles.
    std::vector<std::pair<fs::file_time_type, fs::path>> files;
    for (const auto& entry : fs::directory_iterator(cacheDir, ec)) {
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() == ".umenu") {
            std::error_code tec;
            auto wt = entry.last_write_time(tec);
            if (!tec) files.push_back({ wt, entry.path() });
        }
    }
    if (files.size() > kUMaxCacheFiles) {
        std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) {
            return a.first < b.first;
        });
        const size_t removeCount = files.size() - kUMaxCacheFiles;
        for (size_t i = 0; i < removeCount; ++i) {
            fs::remove(files[i].second, ec);
        }
    }
    return true;
}

bool LoadUniversalCache(const std::string& cacheDir,
                        const std::string& serverId,
                        const std::string& expectedHashHex,
                        int expectedRawBytes,
                        UniversalMenu& outMenu,
                        std::string& outRaw) {
    outRaw.clear();
    const std::string safeId = SanitizeServerId(serverId);
    if (cacheDir.empty() || safeId.empty() || !IsValidHex8(expectedHashHex)) return false;

    const fs::path target = fs::path(cacheDir) / (safeId + ".umenu");
    std::ifstream ifs(target, std::ios::binary);
    if (!ifs.is_open()) return false;

    std::string header;
    if (!std::getline(ifs, header)) return false;
    if (!header.empty() && header.back() == '\r') header.pop_back();
    const std::string_view pfx(kCacheHeaderPrefix, sizeof(kCacheHeaderPrefix) - 1);
    if (header.size() <= pfx.size() || std::string_view(header).substr(0, pfx.size()) != pfx) return false;

    const auto f = SplitChar(std::string_view(header).substr(pfx.size()), '|');
    if (f.size() < 4) return false;

    const std::string lowExpected = ToLowerAscii(expectedHashHex);
    if (ToLowerAscii(f[0]) != lowExpected) return false;

    int hdrBytes = 0;
    if (!ParseIntField(f[1], hdrBytes, 1, kUMaxRawBytes)) return false;
    if (expectedRawBytes > 0 && hdrBytes != expectedRawBytes) return false;

    std::ostringstream oss;
    oss << ifs.rdbuf();
    std::string body = oss.str();
    if (static_cast<int>(body.size()) != hdrBytes) return false;
    if (FormatHex8(Fnv1a32(body)) != lowExpected) return false;

    std::string err;
    if (!ParseUniversalManifest(body, outMenu, err)) return false;
    outRaw = std::move(body);
    return true;
}

size_t ClearUniversalCache(const std::string& cacheDir) {
    if (cacheDir.empty()) return 0;
    std::error_code ec;
    if (!fs::exists(cacheDir, ec)) return 0;
    size_t removed = 0;
    for (const auto& entry : fs::directory_iterator(cacheDir, ec)) {
        if (!entry.is_regular_file()) continue;
        const auto ext = entry.path().extension();
        if (ext == ".umenu" || ext == ".tmp") {
            if (fs::remove(entry.path(), ec)) ++removed;
        }
    }
    return removed;
}

std::string ExpandUniversalVars(std::string_view tmpl, const std::map<std::string, std::string>& vars) {
    std::string out;
    out.reserve(tmpl.size() + 16);
    size_t i = 0;
    while (i < tmpl.size()) {
        if (tmpl[i] == '{') {
            size_t close = tmpl.find('}', i + 1);
            if (close != std::string_view::npos) {
                std::string_view key = tmpl.substr(i + 1, close - (i + 1));
                if (IsValidVarKey(key)) {
                    auto it = vars.find(std::string(key));
                    if (it != vars.end() && !it->second.empty()) {
                        out.append(it->second);
                    } else {
                        out.append("---");
                    }
                    i = close + 1;
                    continue;
                }
            }
        }
        out.push_back(tmpl[i]);
        ++i;
    }
    return out;
}

bool FeedUniversalMenuGlyphs(DynamicGlyphTracker& tracker, const UniversalMenu& menu) {
    bool added = false;
    added |= tracker.FeedUtf8(menu.title);
    added |= tracker.FeedUtf8(menu.subtitle);
    added |= tracker.FeedUtf8(menu.badge);
    added |= tracker.FeedUtf8(menu.footerHint);
    for (const auto& p : menu.pages) {
        added |= tracker.FeedUtf8(p.kicker);
        added |= tracker.FeedUtf8(p.title);
        added |= tracker.FeedUtf8(p.desc);
        added |= tracker.FeedUtf8(p.cmdHint);
        for (const auto& s : p.sections) {
            added |= tracker.FeedUtf8(s.title);
            for (const auto& it : s.items) {
                added |= tracker.FeedUtf8(it.label);
                added |= tracker.FeedUtf8(it.sub);
                added |= tracker.FeedUtf8(it.extra);
            }
        }
    }
    return added;
}

} // namespace in4
