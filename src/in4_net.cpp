#include "in4_net.h"
#include <charconv>
#include <vector>

namespace in4 {

namespace {

bool ParseIntStrict(std::string_view s, int& out, int minVal, int maxVal) noexcept {
    if (s.empty() || s.size() > 10) return false;
    if (s.size() > 1 && s[0] == '0') return false;
    int val = 0;
    auto res = std::from_chars(s.data(), s.data() + s.size(), val);
    if (res.ec != std::errc{} || res.ptr != s.data() + s.size()) return false;
    if (val < minVal || val > maxVal) return false;
    out = val;
    return true;
}

std::vector<std::string_view> SplitPipe(std::string_view s) {
    std::vector<std::string_view> parts;
    size_t start = 0;
    while (start <= s.size()) {
        size_t pos = s.find('|', start);
        if (pos == std::string_view::npos) {
            parts.push_back(s.substr(start));
            break;
        }
        parts.push_back(s.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

bool HasCap(std::string_view caps, std::string_view wanted) noexcept {
    size_t start = 0;
    while (start <= caps.size()) {
        size_t pos = caps.find(',', start);
        std::string_view token = (pos == std::string_view::npos)
            ? caps.substr(start)
            : caps.substr(start, pos - start);
        if (token == wanted) return true;
        if (pos == std::string_view::npos) break;
        start = pos + 1;
    }
    return false;
}

void SetToast(AppState& state, int code, int itemIdx, const ShopCatalog& catalog, double nowSec) {
    std::string text;
    bool isError = false;
    bool isWarn = false;

    if (code == kAckOk) {
        const ShopItem* it = catalog.FindByIdx(itemIdx);
        text = it ? ("已购买: " + it->name) : "购买成功";
    } else if (code == kAckRtdSent) {
        text = "已触发免费幸运骰子 (!rtd)";
    } else if (code == kAckRateLimit) {
        isWarn = true;
        text = AckCodeToText(code);
    } else {
        isError = true;
        text = AckCodeToText(code);
    }

    state.toast.active = true;
    state.toast.isError = isError;
    state.toast.isWarn = isWarn;
    state.toast.text = std::move(text);
    state.toast.expireAt = nowSec + 3.5;
}

} // namespace

std::string TruncateUtf8(std::string_view input, size_t maxBytes) {
    if (input.size() <= maxBytes) return std::string(input);
    size_t cut = maxBytes;
    while (cut > 0) {
        const auto ch = static_cast<unsigned char>(input[cut]);
        if ((ch & 0xC0u) != 0x80u) break;
        --cut;
    }
    return std::string(input.substr(0, cut));
}

bool IsIn4WireMessage(std::string_view raw) noexcept {
    return raw.size() >= kWirePrefixLen && raw.substr(0, kWirePrefixLen) == std::string_view(kWirePrefix, kWirePrefixLen);
}

ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              AppState& state,
                              double nowSec) {
    if (!IsIn4WireMessage(raw)) {
        return ParseResult::Ignored;
    }

    std::string_view payload = raw.substr(kWirePrefixLen);
    if (payload.empty() || payload.size() > kMaxPayload) {
        return ParseResult::ConsumedBad;
    }

    // Strip optional trailing newline added by some GoldSrc relays
    while (!payload.empty() && (payload.back() == '\n' || payload.back() == '\r')) {
        payload.remove_suffix(1);
    }

    const auto f = SplitPipe(payload);
    if (f.empty()) return ParseResult::ConsumedBad;

    const std::string_view type = f[0];

    if (type == "HELLO") {
        if (f.size() < 4) return ParseResult::ConsumedBad;
        int proto = 0, shopVer = 0;
        if (!ParseIntStrict(f[1], proto, 1, 999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], shopVer, 1, 9999)) return ParseResult::ConsumedBad;
        state.connected = true;
        state.serverProtoVer = proto;
        state.serverShopVer = shopVer;
        state.hasBuyCap = HasCap(f[3], "buy");
        state.shopVerMismatch = (catalog.catalogVer > 0 && shopVer != catalog.catalogVer);
        return ParseResult::Consumed;
    }

    if (type == "OPEN") {
        if (f.size() < 2) return ParseResult::ConsumedBad;
        if (f[1] == "buy") {
            state.openRequested = true;
            return ParseResult::Consumed;
        }
        return ParseResult::ConsumedBad;
    }

    if (type == "CLOSE") {
        if (f.size() < 2) return ParseResult::ConsumedBad;
        if (f[1] == "*" || f[1] == "buy") {
            state.closeRequested = true;
            if (f[1] == "*") state.pendingBuyLock = false;
            return ParseResult::Consumed;
        }
        return ParseResult::ConsumedBad;
    }

    if (type == "BUY") {
        // BUY|<seq>|<money>|<flags>|<maxAp>|<lastIdx>
        if (f.size() < 6) return ParseResult::ConsumedBad;
        int seq = 0, money = 0, flags = 0, maxAp = 0, lastIdx = 0;
        if (!ParseIntStrict(f[1], seq, 1, 999999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], money, 0, 999999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[3], flags, 0, 255)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[4], maxAp, 0, 10000)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[5], lastIdx, 0, 99)) return ParseResult::ConsumedBad;

        state.buy.valid = true;
        state.buy.seq = seq;
        state.buy.money = money;
        state.buy.flags = static_cast<uint32_t>(flags);
        state.buy.maxAp = maxAp;
        state.buy.lastIdx = lastIdx;
        return ParseResult::Consumed;
    }

    if (type == "ACK") {
        // ACK|buy|<seq>|<code>|<itemIdx>|<money>
        if (f.size() < 6 || f[1] != "buy") return ParseResult::ConsumedBad;
        int seq = 0, code = 0, itemIdx = 0, money = 0;
        if (!ParseIntStrict(f[2], seq, 0, 255)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[3], code, 0, 255)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[4], itemIdx, 0, 99)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[5], money, 0, 999999999)) return ParseResult::ConsumedBad;

        state.pendingBuyLock = false;
        state.lastAckSeq = seq;
        state.lastAckCode = code;
        state.lastAckIdx = itemIdx;
        if (state.buy.valid) {
            state.buy.money = money;
        }
        SetToast(state, code, itemIdx, catalog, nowSec);
        return ParseResult::Consumed;
    }

    return ParseResult::ConsumedBad;
}

std::string EncodeHelloCmd(bool enable, int clientVer) {
    return ".in4_hello " + std::string(enable ? "1 " : "0 ") + std::to_string(clientVer);
}

std::string EncodeBuyCmd(int itemIdx, int clientSeq) {
    bool valid = (itemIdx >= 1 && itemIdx <= kShopItemCount)
              || itemIdx == kItemIdxRebuy
              || itemIdx == kItemIdxRtd;
    if (!valid) return {};
    if (clientSeq > 0) {
        return ".in4_cmd buy " + std::to_string(itemIdx) + " " + std::to_string(clientSeq);
    }
    return ".in4_cmd buy " + std::to_string(itemIdx);
}

std::string EncodeSyncCmd(std::string_view scope) {
    if (scope != "buy") return {};
    return ".in4_cmd sync " + std::string(scope);
}

const char* AckCodeToText(int code) noexcept {
    switch (code) {
        case kAckOk:          return "购买成功";
        case kAckNoMoney:     return "金币不足";
        case kAckDead:        return "阵亡状态下无法购买装备";
        case kAckNoSteamId:   return "未取得有效 SteamID，暂时无法消费";
        case kAckInvalidItem: return "无效的商品编号";
        case kAckRateLimit:   return "操作过快，请稍后再试";
        case kAckRtdSent:     return "已触发免费幸运骰子 (!rtd)";
        case kAckNoLastBuy:   return "暂无上次购买记录";
        default:              return "未知返回状态";
    }
}

} // namespace in4
