#pragma once
#include "in4_umenu.h"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace in4 {

constexpr char     kWirePrefix[]   = "\x01IN4|";
constexpr size_t   kWirePrefixLen  = sizeof(kWirePrefix) - 1; // 5 bytes: \x01 I N 4 |
constexpr size_t   kMaxPayload     = 168;
constexpr int      kExpectedProto  = 1;
constexpr int      kShopItemCount  = 48;
constexpr int      kUltGunCount    = 28;
constexpr int      kAwGunCount     = 28;
constexpr int      kWmSkillCount   = 18;
constexpr int      kXpSkillCount   = 11;
constexpr int      kItemIdxRebuy   = 98;
constexpr int      kItemIdxRtd     = 99;
constexpr int      kUltSlotAuto    = 9;
constexpr uint32_t kDefaultHotkey  = 'O'; // 0x4F, does NOT collide with ProjectSvenDivision Home key

enum class PanelId {
    Home      = 0,
    Buy       = 1,
    Ult       = 2,
    Aw        = 3,
    Wm        = 4,
    Xp        = 5,
    Tools     = 6,
    Maps      = 7,
    Farm      = 8,
    Universal = 9,
};

enum class UiMode {
    Standalone = 0,
    In4Deep    = 1,
    Universal  = 2,
};

constexpr size_t kUMaxVars = 128;

struct UniversalRuntimeState {
    bool ready = false;
    bool fromCache = false;
    bool headerSeen = false;
    std::string serverId;
    std::string hashHex;
    int menuVer = 0;
    int rawBytes = 0;
    int totalChunks = 0;
    uint32_t manifestFlags = 0;
    UniversalMenu menu;
    UniversalTransferState transfer;
    std::map<std::string, std::string> vars;
    std::string pendingOpenPage;
    bool needsCacheLookup = false;
    bool needsMissingPull = false;
    bool newlyAssembled = false;
    std::string assembledRaw;
    std::vector<std::string> pendingGlyphTexts;

    void Reset() {
        ready = false;
        fromCache = false;
        headerSeen = false;
        serverId.clear();
        hashHex.clear();
        menuVer = 0;
        rawBytes = 0;
        totalChunks = 0;
        manifestFlags = 0;
        menu = UniversalMenu{};
        transfer.Reset();
        vars.clear();
        pendingOpenPage.clear();
        needsCacheLookup = false;
        needsMissingPull = false;
        newlyAssembled = false;
        assembledRaw.clear();
        pendingGlyphTexts.clear();
    }
};

enum BuyFlags : uint32_t {
    kBuyFlagBounty  = 1u << 0,
    kBuyFlagAlive   = 1u << 1,
    kBuyFlagHasLast = 1u << 2,
};

enum UltFlags : uint32_t {
    kUltFlagAuto   = 1u << 0,
    kUltFlagActive = 1u << 1,
    kUltFlagFree   = 1u << 2,
};

enum AwFlags : uint32_t {
    kAwFlagHudOn = 1u << 0,
    kAwFlagFxOn  = 1u << 1,
};

enum WmFlags : uint32_t {
    kWmFlagPanelOn = 1u << 0,
    kWmFlagFeedOn  = 1u << 1,
    kWmFlagFxOn    = 1u << 2,
};

enum XpFlags : uint32_t {
    kXpFlagShowTag = 1u << 0,
    kXpFlagShowBar = 1u << 1,
    kXpFlagShowLog = 1u << 2,
};

enum AckCode : int {
    kAckOk          = 0,
    kAckNoMoney     = 1,
    kAckDead        = 2,
    kAckNoSteamId   = 3,
    kAckInvalidItem = 4,
    kAckRateLimit   = 5,
    kAckRtdSent     = 6,
    kAckNoLastBuy   = 7,
};

enum UltAckCode : int {
    kUltAckOk      = 0,
    kUltAckLocked  = 1,
    kUltAckBusy    = 2,
    kUltAckBadArgs = 3,
    kUltAckAutoOn  = 4,
    kUltAckAutoOff = 5,
    kUltAckRateLim = 6,
};

enum AwAckCode : int {
    kAwAckHudOn   = 0,
    kAwAckHudOff  = 1,
    kAwAckFxOn    = 2,
    kAwAckFxOff   = 3,
    kAwAckModeR1  = 4,
    kAwAckModeR2  = 5,
    kAwAckModeR3  = 6,
    kAwAckBadArgs = 7,
    kAwAckRateLim = 8,
};

enum WmAckCode : int {
    kWmAckPanelOn  = 0,
    kWmAckPanelOff = 1,
    kWmAckFeedOn   = 2,
    kWmAckFeedOff  = 3,
    kWmAckFxOn     = 4,
    kWmAckFxOff    = 5,
    kWmAckModeSet  = 6,
    kWmAckSkinSet  = 7,
    kWmAckMaskFlip = 8,
    kWmAckReset    = 9,
    kWmAckBadArgs  = 10,
    kWmAckRateLim  = 11,
};

enum XpAckCode : int {
    kXpAckPrestiged = 0,
    kXpAckNeedLv    = 1,
    kXpAckHpUp      = 2,
    kXpAckApUp      = 3,
    kXpAckSkUnlock  = 4,
    kXpAckSkToggle  = 5,
    kXpAckNoCoins   = 6,
    kXpAckMaxTier   = 7,
    kXpAckNeedP1    = 8,
    kXpAckCosSet    = 9,
    kXpAckBadArgs   = 10,
    kXpAckRateLim   = 11,
};

enum FarmAckCode : int {
    kFmAckMode   = 0,
    kFmAckOpt    = 1,
    kFmAckTune   = 2,
    kFmAckPct    = 3,
    kFmAckTuned  = 4,
    kFmAckReset  = 5,
    kFmAckTrait  = 6,
    kFmAckClear  = 7,
    kFmAckFunReq = 8,
    kFmAckBad    = 9,
    kFmAckRL     = 10,
};

enum PadmAckCode : int {
    kPadmAckXpSet   = 1,
    kPadmAckXpAdd   = 2,
    kPadmAckCoin    = 3,
    kPadmAckXpReset = 4,
    kPadmAckMoney   = 5,
    kPadmAckWm      = 6,
    kPadmAckAw      = 7,
    kPadmAckUlt     = 8,
    kPadmAckBad     = 9,
    kPadmAckRL      = 10,
    kPadmAckHeal    = 11,
};

struct ShopCategory {
    int id = 0;
    std::string name;
};

struct ShopItem {
    int idx = 0;          // 1-based index aligned with BuyMenu.as g_items
    std::string id;
    std::string name;
    int price = 0;
    int cat = 0;
    std::string ammo;
    std::string tag;
    bool featured = false;
};

struct ShopCatalog {
    int catalogVer = 0;
    int protoVer = 0;
    std::string defaultHotkey = "O";
    std::vector<ShopCategory> categories;
    std::vector<ShopItem> items;

    const ShopItem* FindByIdx(int idx) const noexcept {
        for (const auto& it : items) {
            if (it.idx == idx) return &it;
        }
        return nullptr;
    }

    const ShopItem* FindById(const std::string& id) const noexcept {
        for (const auto& it : items) {
            if (it.id == id) return &it;
        }
        return nullptr;
    }
};

struct UltEntry {
    int slot = 0;
    std::string name;
    int timeSec = 0;
    int waitSec = 0;
    std::string brief;
};

struct UltGun {
    int idx = 0;          // 0..27 aligned with WeaponMastery.as tags
    std::string tag;
    std::string name;
    int group = 0;
    std::string groupName;
    UltEntry ults[3];
};

struct UltCatalog {
    int ultVer = 0;
    int protoVer = 0;
    std::vector<UltGun> guns;

    const UltGun* FindByIdx(int idx) const noexcept {
        if (idx < 0 || idx >= static_cast<int>(guns.size())) return nullptr;
        return &guns[idx];
    }
};

struct AwGun {
    int idx = 0;
    std::string tag;
    std::string name;
    int group = 0;
    std::string crown;
    std::string stages[5];
};

struct AwCatalog {
    int awVer = 0;
    int gates[6] = { 0, 500, 1500, 3000, 5000, 10000 };
    std::vector<AwGun> guns;

    const AwGun* FindByIdx(int idx) const noexcept {
        if (idx < 0 || idx >= static_cast<int>(guns.size())) return nullptr;
        return &guns[idx];
    }
};

struct WmSkill {
    int idx = 0;
    std::string name;
    std::string detail;
    std::vector<std::string> guns;
};

struct WmCatalog {
    int wmVer = 0;
    std::vector<WmSkill> skills;
    std::vector<std::string> fxLabels;
    std::vector<std::string> fxPresets;
    std::vector<std::string> fxSkins;
    std::vector<int> fxUnlock;
    std::vector<std::string> milestones;
    std::vector<int> thresholds;
    std::vector<std::string> gunNames;
};

struct XpSkill {
    int idx = 0;
    std::string shortName;
    std::string brief;
    std::string fullName;
};

struct XpCatalog {
    int xpVer = 0;
    int prestigeStep = 300;
    int maxStatTier = 8;
    std::vector<XpSkill> skills;
    std::vector<std::string> auras;
};

struct MapEntry {
    std::string name;
    int cat = 0;
};

struct MapCatalog {
    int mapsVer = 0;
    std::vector<ShopCategory> categories;
    std::vector<MapEntry> maps;
};

struct FarmEventDef {
    int id = 0;
    std::string name;
    std::string desc;
};

struct FarmCatalog {
    int farmVer = 0;
    std::vector<std::string> features; // 15
    std::vector<std::string> tuning;   // 7
    std::vector<std::string> traits;   // 50 (index 0 = trait #1)
    std::vector<FarmEventDef> events;  // 4
};

struct BuySnapshot {
    bool valid = false;
    int seq = 0;
    int money = 0;
    uint32_t flags = 0;
    int maxAp = 100;
    int lastIdx = 0;

    bool HasBounty() const noexcept { return (flags & kBuyFlagBounty) != 0; }
    bool IsAlive() const noexcept   { return (flags & kBuyFlagAlive) != 0; }
    bool HasLast() const noexcept   { return (flags & kBuyFlagHasLast) != 0 && lastIdx > 0; }
    int  FinalPrice(int basePrice) const noexcept {
        return HasBounty() ? ((basePrice * 80) / 100) : basePrice;
    }
};

struct UltSnapshot {
    bool valid = false;
    int seq = 0;
    int curGun = -1;      // -1 = non-weapon / unknown, 0..27 = held weapon
    uint32_t flags = 0;
    int limits[kUltGunCount] = {}; // -1=locked, 0=lv100, 1=rank3, 2=rank5
    int picks[kUltGunCount]  = {}; // 0..2 active slot

    UltSnapshot() {
        for (int i = 0; i < kUltGunCount; ++i) {
            limits[i] = -1;
            picks[i] = 0;
        }
    }

    bool IsAuto() const noexcept   { return (flags & kUltFlagAuto) != 0; }
    bool IsActive() const noexcept { return (flags & kUltFlagActive) != 0; }
    bool IsFree() const noexcept   { return (flags & kUltFlagFree) != 0; }
};

struct AwSnapshot {
    bool valid = false;
    bool hasPart0 = false;
    bool hasPart1 = false;
    int seq = 0;
    int curGun = -1;
    int collection = 0;
    uint32_t flags = 0; // bit0=showAw, bit1=fx, bit2..3=modeR (1..3)
    int ranks[kAwGunCount] = {};
    int ax[kAwGunCount]    = {};

    bool IsHudOn() const noexcept { return (flags & kAwFlagHudOn) != 0; }
    bool IsFxOn() const noexcept  { return (flags & kAwFlagFxOn) != 0; }
    int  ModeR() const noexcept {
        int m = static_cast<int>((flags >> 2) & 3u);
        return (m >= 1 && m <= 3) ? m : 2;
    }
};

struct WmSnapshot {
    bool valid = false;
    int seq = 0;
    int curGroup = -1;
    uint32_t flags = 0;   // bit0=panel, bit1=feed, bit2=fx
    int fxMode = 1;       // 0..3
    int fxColor = 0;      // 0..5
    uint32_t fxMask = 0;  // 19-bit
    uint32_t modeFx = 0;  // 3-bit inverted (0=on, 1=off)
    int lv[kWmSkillCount]   = {};
    int prog[kWmSkillCount] = {};
    int total = 0, credited = 0, chain = 0;
    int best = 0, topMulti = 0, single = 0, dps = 0, fastest = 0;
    int kills[kAwGunCount] = {};

    bool IsPanelOn() const noexcept { return (flags & kWmFlagPanelOn) != 0; }
    bool IsFeedOn()  const noexcept { return (flags & kWmFlagFeedOn) != 0; }
    bool IsFxOn()    const noexcept { return (flags & kWmFlagFxOn) != 0; }
    bool IsFxBitOn(int b) const noexcept { return b >= 0 && b < 19 && ((fxMask & (1u << b)) != 0); }
    bool IsModeFxOn(int b) const noexcept { return b >= 0 && b < 3 && ((modeFx & (1u << b)) == 0); }
};

struct XpSnapshot {
    bool valid = false;
    int seq = 0;
    int prestige = 0, level = 1, xp = 0, need = 1, pool = 0, coins = 0, totalKills = 0;
    uint32_t unlockedMask = 0, enabledMask = 0, flags = 0;
    int hpTier = 0, apTier = 0, auraStyle = 0, gearStyle = 1;

    bool ShowTag() const noexcept { return (flags & kXpFlagShowTag) != 0; }
    bool ShowBar() const noexcept { return (flags & kXpFlagShowBar) != 0; }
    bool ShowLog() const noexcept { return (flags & kXpFlagShowLog) != 0; }
    bool IsSkillUnlocked(int idx) const noexcept { return idx >= 0 && idx < kXpSkillCount && (unlockedMask & (1u << idx)) != 0; }
    bool IsSkillEnabled(int idx)  const noexcept { return idx >= 0 && idx < kXpSkillCount && (enabledMask & (1u << idx)) != 0; }
    int  MaxHp() const noexcept { return 100 + hpTier * 25; }
    int  MaxAp() const noexcept { return 100 + apTier * 25; }
};

struct FarmSnapshot {
    bool valid = false;
    int seq = 0;
    int mode = 0;         // 0=off, 1=low, 2=normal, 3=frenzy
    bool ready = false;
    bool tuned = false;
    int farmPct = 100;
    uint32_t optMask = 0;  // 15 bits
    uint32_t tuneMask = 0; // 7 bits
    uint32_t disLo = 0;    // traits 1..25 disabled
    uint32_t disHi = 0;    // traits 26..50 disabled
    int live = 0, cap = 0, tracked = 0;
    int world = 0, bosses = 0, chaos = 0;
    bool blood = false, paused = false;
    int perSpawn = 0, perProbe = 0, perUpdate = 0, peakMs = 0;
    int entCur = 0, entMax = 0;
    struct OnlinePlayer {
        int slot = 0;
        std::string name;
    };
    struct AdminTargetSnapshot {
        bool valid = false;
        int seq = 0;
        int slot = 0;
        int prestige = 0;
        int level = 1;
        int coins = 0;
        int money = 0;
        int hpTier = 0;
        int apTier = 0;
        bool hasWm = false;
        int wmLv[kWmSkillCount] = {};
        bool hasAw = false;
        int awRank[kAwGunCount] = {};
    };
    int onlinePlayersSeq = 0;
    std::vector<OnlinePlayer> onlinePlayers;
    AdminTargetSnapshot target;

    bool IsOptOn(int idx) const noexcept   { return idx >= 0 && idx < 15 && (optMask & (1u << idx)) != 0; }
    bool IsTuneOn(int idx) const noexcept  { return idx >= 0 && idx < 7  && (tuneMask & (1u << idx)) != 0; }
    bool IsTraitOn(int id1) const noexcept {
        if (id1 < 1 || id1 > 50) return false;
        if (id1 <= 25) return (disLo & (1u << (id1 - 1))) == 0;
        return (disHi & (1u << (id1 - 26))) == 0;
    }
};

struct ToastMessage {
    bool active = false;
    bool isError = false;
    bool isWarn = false;
    std::string text;
    double expireAt = 0.0;
};

struct AppState {
    bool connected = false;
    bool userOptedOut = false; // Set when player clicks "切回原版菜单"; prevents auto-hello on O key until re-enabled
    bool hasBuyCap   = false;
    bool hasUltCap   = false;
    bool hasAwCap    = false;
    bool hasWmCap    = false;
    bool hasXpCap    = false;
    bool hasFarmCap  = false;
    bool hasUmenuCap = false;
    bool shopVerMismatch = false;
    bool ultVerMismatch  = false;
    bool awVerMismatch   = false;
    bool wmVerMismatch   = false;
    bool xpVerMismatch   = false;
    int serverProtoVer = 0;
    int serverShopVer  = 0;
    int serverUltVer   = 0;
    int serverAwVer    = 0;
    int serverWmVer    = 0;
    int serverXpVer    = 0;
    uint32_t permFlags = 0; // bit0 = admin

    bool openRequested = false;
    PanelId openTarget = PanelId::Home;
    int openWmTab = 0; // 0=skills, 1=fx, 2=records
    bool closeRequested = false;

    bool pendingBuyLock = false;
    double pendingLockUntil = 0.0;
    bool pendingUltLock = false;
    double pendingUltLockUntil = 0.0;
    bool pendingAwLock = false;
    double pendingAwLockUntil = 0.0;
    bool pendingWmLock = false;
    double pendingWmLockUntil = 0.0;
    bool pendingXpLock = false;
    double pendingXpLockUntil = 0.0;
    bool pendingFarmLock = false;
    double pendingFarmLockUntil = 0.0;

    PanelId activePanel = PanelId::Home;
    BuySnapshot  buy;
    UltSnapshot  ult;
    AwSnapshot   aw;
    WmSnapshot   wm;
    XpSnapshot            xp;
    FarmSnapshot          farm;
    UniversalRuntimeState umenu;

    int lastAckSeq = 0;
    int lastAckCode = -1;
    int lastAckIdx = 0;
    int lastUltAckSeq = 0;
    int lastUltAckCode = -1;
    int lastAwAckSeq = 0;
    int lastAwAckCode = -1;
    int lastWmAckSeq = 0;
    int lastWmAckCode = -1;
    int lastXpAckSeq = 0;
    int lastXpAckCode = -1;
    ToastMessage toast;

    bool IsAdmin() const noexcept { return (permFlags & 1u) != 0; }
    bool HasIn4DeepCaps() const noexcept {
        return hasBuyCap || hasUltCap || hasAwCap || hasWmCap || hasXpCap || hasFarmCap;
    }
    UiMode ActiveMode() const noexcept {
        if (connected && HasIn4DeepCaps()) return UiMode::In4Deep;
        if (connected && hasUmenuCap)      return UiMode::Universal;
        return UiMode::Standalone;
    }

    void ResetSession() {
        connected = false;
        hasBuyCap   = false;
        hasUltCap   = false;
        hasAwCap    = false;
        hasWmCap    = false;
        hasXpCap    = false;
        hasFarmCap  = false;
        hasUmenuCap = false;
        shopVerMismatch = false;
        ultVerMismatch  = false;
        awVerMismatch   = false;
        wmVerMismatch   = false;
        xpVerMismatch   = false;
        serverProtoVer = 0;
        serverShopVer  = 0;
        serverUltVer   = 0;
        serverAwVer    = 0;
        serverWmVer    = 0;
        serverXpVer    = 0;
        permFlags = 0;
        openRequested = false;
        openTarget = PanelId::Home;
        openWmTab = 0;
        closeRequested = false;
        pendingBuyLock = false;
        pendingLockUntil = 0.0;
        pendingUltLock = false;
        pendingUltLockUntil = 0.0;
        pendingAwLock = false;
        pendingAwLockUntil = 0.0;
        pendingWmLock = false;
        pendingWmLockUntil = 0.0;
        pendingXpLock = false;
        pendingXpLockUntil = 0.0;
        pendingFarmLock = false;
        pendingFarmLockUntil = 0.0;
        activePanel = PanelId::Home;
        buy  = BuySnapshot{};
        ult  = UltSnapshot{};
        aw   = AwSnapshot{};
        wm   = WmSnapshot{};
        xp    = XpSnapshot{};
        farm  = FarmSnapshot{};
        umenu.Reset();
        lastAckSeq = 0;
        lastAckCode = -1;
        lastAckIdx = 0;
        lastUltAckSeq = 0;
        lastUltAckCode = -1;
        lastAwAckSeq = 0;
        lastAwAckCode = -1;
        lastWmAckSeq = 0;
        lastWmAckCode = -1;
        lastXpAckSeq = 0;
        lastXpAckCode = -1;
        toast = ToastMessage{};
    }
};

} // namespace in4
