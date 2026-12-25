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
constexpr int      kItemIdxRebuy   = 98;
constexpr int      kItemIdxRtd     = 99;
constexpr uint32_t kDefaultHotkey  = 'O'; // 0x4F, does NOT collide with ProjectSvenDivision Home key

enum BuyFlags : uint32_t {
    kBuyFlagBounty  = 1u << 0,
    kBuyFlagAlive   = 1u << 1,
    kBuyFlagHasLast = 1u << 2,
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
    bool shopVerMismatch = false;
    int serverProtoVer = 0;
    int serverShopVer = 0;
    bool openRequested = false;
    bool closeRequested = false;
    bool pendingBuyLock = false;
    double pendingLockUntil = 0.0;

    BuySnapshot buy;
    int lastAckSeq = 0;
    int lastAckCode = -1;
    int lastAckIdx = 0;
    ToastMessage toast;

    void ResetSession() {
        connected = false;
        hasBuyCap = false;
        shopVerMismatch = false;
        serverProtoVer = 0;
        serverShopVer = 0;
        openRequested = false;
        closeRequested = false;
        pendingBuyLock = false;
        pendingLockUntil = 0.0;
        buy = BuySnapshot{};
        lastAckSeq = 0;
        lastAckCode = -1;
        lastAckIdx = 0;
        toast = ToastMessage{};
    }
};

} // namespace in4
