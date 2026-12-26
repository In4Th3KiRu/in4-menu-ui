#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace in4 {

constexpr char     kWirePrefix[]   = "\x01IN4|";
constexpr size_t   kWirePrefixLen  = sizeof(kWirePrefix) - 1; // 5 bytes: \x01 I N 4 |
constexpr size_t   kMaxPayload     = 168;
constexpr int      kExpectedProto  = 1;
constexpr int      kShopItemCount  = 28;
constexpr int      kUltGunCount    = 28;
constexpr int      kAwGunCount     = 28;
constexpr int      kItemIdxRebuy   = 98;
constexpr int      kItemIdxRtd     = 99;
constexpr int      kUltSlotAuto    = 9;
constexpr uint32_t kDefaultHotkey  = 'O'; // 0x4F, does NOT collide with ProjectSvenDivision Home key

enum class PanelId {
    Home = 0,
    Buy  = 1,
    Ult  = 2,
    Aw   = 3,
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

struct ToastMessage {
    bool active = false;
    bool isError = false;
    bool isWarn = false;
    std::string text;
    double expireAt = 0.0;
};

struct AppState {
    bool connected = false;
    bool hasBuyCap = false;
    bool hasUltCap = false;
    bool hasAwCap  = false;
    bool shopVerMismatch = false;
    bool ultVerMismatch  = false;
    bool awVerMismatch   = false;
    int serverProtoVer = 0;
    int serverShopVer  = 0;
    int serverUltVer   = 0;
    int serverAwVer    = 0;
    uint32_t permFlags = 0; // bit0 = admin

    bool openRequested = false;
    PanelId openTarget = PanelId::Home;
    bool closeRequested = false;

    bool pendingBuyLock = false;
    double pendingLockUntil = 0.0;
    bool pendingUltLock = false;
    double pendingUltLockUntil = 0.0;
    bool pendingAwLock = false;
    double pendingAwLockUntil = 0.0;

    PanelId activePanel = PanelId::Home;
    BuySnapshot buy;
    UltSnapshot ult;
    AwSnapshot  aw;

    int lastAckSeq = 0;
    int lastAckCode = -1;
    int lastAckIdx = 0;
    int lastUltAckSeq = 0;
    int lastUltAckCode = -1;
    int lastAwAckSeq = 0;
    int lastAwAckCode = -1;
    ToastMessage toast;

    bool IsAdmin() const noexcept { return (permFlags & 1u) != 0; }

    void ResetSession() {
        connected = false;
        hasBuyCap = false;
        hasUltCap = false;
        hasAwCap  = false;
        shopVerMismatch = false;
        ultVerMismatch  = false;
        awVerMismatch   = false;
        serverProtoVer = 0;
        serverShopVer  = 0;
        serverUltVer   = 0;
        serverAwVer    = 0;
        permFlags = 0;
        openRequested = false;
        openTarget = PanelId::Home;
        closeRequested = false;
        pendingBuyLock = false;
        pendingLockUntil = 0.0;
        pendingUltLock = false;
        pendingUltLockUntil = 0.0;
        pendingAwLock = false;
        pendingAwLockUntil = 0.0;
        activePanel = PanelId::Home;
        buy = BuySnapshot{};
        ult = UltSnapshot{};
        aw  = AwSnapshot{};
        lastAckSeq = 0;
        lastAckCode = -1;
        lastAckIdx = 0;
        lastUltAckSeq = 0;
        lastUltAckCode = -1;
        lastAwAckSeq = 0;
        lastAwAckCode = -1;
        toast = ToastMessage{};
    }
};

} // namespace in4
