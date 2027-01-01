#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace in4 {

class DynamicGlyphTracker;

constexpr int    kUMenuSchemaVer      = 1;
constexpr int    kUMaxRawBytes        = 65536;
constexpr int    kUMaxChunks          = 600;
constexpr int    kUMaxPages           = 24;
constexpr int    kUMaxSectionsPerPage = 32;
constexpr int    kUMaxItems           = 1024;
constexpr size_t kUChunkChars         = 140;
constexpr size_t kUMaxCacheFiles      = 32;

enum class UniversalAccent {
    Orange = 0,
    Amber  = 1,
    Green  = 2,
    Red    = 3,
    Cyan   = 4,
    Muted  = 5,
};

enum class UniversalLayout {
    Grid = 0,
    List = 1,
    Maps = 2,
};

enum class UniversalItemKind {
    Cmd     = 0,
    Confirm = 1,
    Toggle  = 2,
    Input   = 3,
    Nav     = 4,
    Kpi     = 5,
    Text    = 6,
    Map     = 7,
};

enum UniversalItemFlags : uint32_t {
    kUItemCloseAfter = 1u << 0,
    kUItemAdminOnly  = 1u << 1,
    kUItemServerAct  = 1u << 2,
};

struct UniversalItem {
    UniversalItemKind kind = UniversalItemKind::Cmd;
    std::string id;
    std::string label;
    std::string sub;
    std::string cmd;
    uint32_t flags = 0;
    UniversalAccent accent = UniversalAccent::Orange;
    std::string extra; // Toggle varKey, Input placeholder, Nav targetPage, Kpi value tmpl, Map category

    bool CloseAfter() const noexcept { return (flags & kUItemCloseAfter) != 0; }
    bool AdminOnly() const noexcept  { return (flags & kUItemAdminOnly) != 0; }
    bool IsServerAct() const noexcept { return (flags & kUItemServerAct) != 0; }
};

struct UniversalSection {
    std::string title;
    int cols = 4;
    bool adminOnly = false;
    std::vector<UniversalItem> items;
};

struct UniversalPage {
    std::string id;
    std::string kicker;
    std::string title;
    std::string desc;
    std::string cmdHint;
    UniversalAccent accent = UniversalAccent::Orange;
    bool adminOnly = false;
    bool searchable = false;
    int cols = 4;
    UniversalLayout layout = UniversalLayout::Grid;
    std::vector<UniversalSection> sections;
};

struct UniversalMenu {
    int schemaVer = kUMenuSchemaVer;
    std::string serverId = "universal";
    std::string title = "通用功能菜单";
    std::string subtitle = "SHD // UNIVERSAL TERMINAL";
    std::string badge = "通用模式";
    std::string footerHint = "[O]/[ESC] 关闭  |  安全白名单已启用";
    int homeCols = 2;
    std::vector<UniversalPage> pages;

    const UniversalPage* FindPage(std::string_view pageId) const noexcept {
        for (const auto& p : pages) {
            if (p.id == pageId) return &p;
        }
        return nullptr;
    }

    size_t TotalItemCount() const noexcept {
        size_t total = 0;
        for (const auto& p : pages) {
            for (const auto& s : p.sections) {
                total += s.items.size();
            }
        }
        return total;
    }
};

// Hash & Base64URL helpers (bit-identical to server/In4UniversalMenu.as).
uint32_t Fnv1a32(std::string_view data) noexcept;
std::string FormatHex8(uint32_t val);
bool IsValidHex8(std::string_view s) noexcept;
std::string Base64UrlEncode(std::string_view raw);
bool Base64UrlDecode(std::string_view b64, std::string& out);

// Canonical TSV manifest serialization & parsing.
std::string SerializeUniversalManifest(const UniversalMenu& menu);
bool ParseUniversalManifest(std::string_view raw, UniversalMenu& out, std::string& err);

// Human-friendly INI config parser (matches server/in4_universal_menu.cfg).
bool ParseUniversalConfigIni(std::string_view iniText, UniversalMenu& out, std::string& err);
bool LoadUniversalConfigIniFromFile(const std::string& path, UniversalMenu& out, std::string& err);

// Built-in fallback menu for zero-config standalone use on any Sven Co-op server.
UniversalMenu BuildBuiltinFallbackMenu();
UniversalMenu BuildBuiltinFallbackMenuEn();

// Chunked transfer reassembler.
struct UniversalTransferState {
    bool inProgress = false;
    std::string serverId;
    std::string hashHex;
    int rawBytes = 0;
    int totalChunks = 0;
    int menuVer = 0;
    uint32_t flags = 0;
    std::vector<std::string> chunks;
    std::vector<uint8_t> received;
    int receivedCount = 0;

    void Reset();
    void BeginTransfer(std::string_view srvId, std::string_view hash, int bytes, int chunkCount, int ver, uint32_t flg);
    bool AcceptChunk(std::string_view hash, int idx, std::string_view b64);
    bool IsComplete() const noexcept;
    int FindFirstMissingChunk() const noexcept;
    bool TryAssemble(UniversalMenu& outMenu, std::string& outRaw, std::string& err) const;
};

// Per-server disk cache.
std::string SanitizeServerId(std::string_view raw);
bool SaveUniversalCache(const std::string& cacheDir,
                        const std::string& serverId,
                        const std::string& hashHex,
                        int menuVer,
                        uint32_t flags,
                        std::string_view rawManifest);
bool LoadUniversalCache(const std::string& cacheDir,
                        const std::string& serverId,
                        const std::string& expectedHashHex,
                        int expectedRawBytes,
                        UniversalMenu& outMenu,
                        std::string& outRaw);
size_t ClearUniversalCache(const std::string& cacheDir);

// Single-pass template variable expander ({key} -> value or "---").
std::string ExpandUniversalVars(std::string_view tmpl, const std::map<std::string, std::string>& vars);

// Feeds all displayable UTF-8 text from a menu into DynamicGlyphTracker.
bool FeedUniversalMenuGlyphs(DynamicGlyphTracker& tracker, const UniversalMenu& menu);

} // namespace in4
