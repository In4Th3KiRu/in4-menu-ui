#include "in4_net.h"
#include "in4_cmd_guard.h"
#include <algorithm>
#include <cctype>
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

void SetBuyToast(AppState& state, int code, int itemIdx, const ShopCatalog& catalog, double nowSec) {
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

void SetUltToast(AppState& state, int code, int gunIdx, int slot, const UltCatalog& ultCatalog, double nowSec) {
    std::string text;
    bool isError = false;
    bool isWarn = false;

    if (code == kUltAckOk) {
        const UltGun* g = ultCatalog.FindByIdx(gunIdx);
        if (g && slot >= 0 && slot <= 2) {
            text = "已装备 " + g->name + " 大招: " + g->ults[slot].name;
        } else {
            text = "大招已装备";
        }
    } else if (code == kUltAckAutoOn || code == kUltAckAutoOff) {
        text = UltAckCodeToText(code);
    } else if (code == kUltAckRateLim || code == kUltAckBusy) {
        isWarn = true;
        text = UltAckCodeToText(code);
    } else {
        isError = true;
        text = UltAckCodeToText(code);
    }

    state.toast.active = true;
    state.toast.isError = isError;
    state.toast.isWarn = isWarn;
    state.toast.text = std::move(text);
    state.toast.expireAt = nowSec + 3.5;
}

void SetAwToast(AppState& state, int code, double nowSec) {
    const bool isWarn = (code == kAwAckRateLim);
    const bool isErr  = (code == kAwAckBadArgs);
    state.toast.active = true;
    state.toast.isError = isErr;
    state.toast.isWarn = isWarn;
    state.toast.text = AwAckCodeToText(code);
    state.toast.expireAt = nowSec + 3.5;
}

void SetWmToast(AppState& state, int code, double nowSec) {
    state.toast.active = true;
    state.toast.isError = (code == kWmAckBadArgs);
    state.toast.isWarn = (code == kWmAckRateLim);
    state.toast.text = WmAckCodeToText(code);
    state.toast.expireAt = nowSec + 3.5;
}

void SetXpToast(AppState& state, int code, double nowSec) {
    state.toast.active = true;
    state.toast.isError = (code == kXpAckNoCoins || code == kXpAckBadArgs);
    state.toast.isWarn  = (code == kXpAckNeedLv || code == kXpAckMaxTier || code == kXpAckNeedP1 || code == kXpAckRateLim);
    state.toast.text = XpAckCodeToText(code);
    state.toast.expireAt = nowSec + 3.5;
}

void SetFarmToast(AppState& state, int code, double nowSec) {
    state.toast.active = true;
    state.toast.isError = (code == kFmAckBad);
    state.toast.isWarn  = (code == kFmAckFunReq || code == kFmAckRL);
    state.toast.text = FarmAckCodeToText(code);
    state.toast.expireAt = nowSec + 3.5;
}

void SetPadmToast(AppState& state, int code, double nowSec) {
    state.toast.active = true;
    state.toast.isError = (code == kPadmAckBad);
    state.toast.isWarn  = (code == kPadmAckRL);
    state.toast.text = PadmAckCodeToText(code);
    state.toast.expireAt = nowSec + 3.5;
}

bool IsValidVarKeyStrict(std::string_view key) noexcept {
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

std::string ToLowerHexAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

bool ParseCommaInts(std::string_view s, int* out, int expected, int minVal, int maxVal) noexcept {
    int count = 0;
    size_t start = 0;
    while (start <= s.size()) {
        size_t pos = s.find(',', start);
        std::string_view tok = (pos == std::string_view::npos) ? s.substr(start) : s.substr(start, pos - start);
        if (count >= expected) return false;
        if (!ParseIntStrict(tok, out[count], minVal, maxVal)) return false;
        ++count;
        if (pos == std::string_view::npos) break;
        start = pos + 1;
    }
    return count == expected;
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
                              const UltCatalog& ultCatalog,
                              const AwCatalog& awCatalog,
                              const WmCatalog& wmCatalog,
                              const XpCatalog& xpCatalog,
                              AppState& state,
                              double nowSec) {
    if (!IsIn4WireMessage(raw)) {
        return ParseResult::Ignored;
    }

    std::string_view payload = raw.substr(kWirePrefixLen);
    if (payload.empty() || payload.size() > kMaxPayload) {
        return ParseResult::ConsumedBad;
    }

    while (!payload.empty() && (payload.back() == '\n' || payload.back() == '\r')) {
        payload.remove_suffix(1);
    }

    const auto f = SplitPipe(payload);
    if (f.empty()) return ParseResult::ConsumedBad;

    const std::string_view type = f[0];

    if (type == "HELLO") {
        // v1: HELLO|proto|shopVer|caps
        // v2: HELLO|proto|shopVer|caps|ultVer|permFlags
        // v3: HELLO|proto|shopVer|caps|ultVer|permFlags|awVer
        if (f.size() < 4) return ParseResult::ConsumedBad;
        int proto = 0, shopVer = 0;
        if (!ParseIntStrict(f[1], proto, 1, 999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], shopVer, 0, 9999)) return ParseResult::ConsumedBad;
        state.connected = true;
        state.serverProtoVer = proto;
        state.serverShopVer = shopVer;
        state.hasBuyCap   = HasCap(f[3], "buy");
        state.hasUltCap   = HasCap(f[3], "ult");
        state.hasAwCap    = HasCap(f[3], "aw");
        state.hasWmCap    = HasCap(f[3], "wm");
        state.hasXpCap    = HasCap(f[3], "xp");
        state.hasFarmCap  = HasCap(f[3], "farm");
        state.hasUmenuCap = HasCap(f[3], "umenu");
        state.shopVerMismatch = (shopVer > 0 && catalog.catalogVer > 0 && shopVer != catalog.catalogVer);

        if (f.size() >= 5) {
            int ultVer = 0;
            if (ParseIntStrict(f[4], ultVer, 0, 9999)) {
                state.serverUltVer = ultVer;
                state.ultVerMismatch = (ultVer > 0 && ultCatalog.ultVer > 0 && ultVer != ultCatalog.ultVer);
            }
        }
        if (f.size() >= 6) {
            int perms = 0;
            if (ParseIntStrict(f[5], perms, 0, 65535)) {
                state.permFlags = static_cast<uint32_t>(perms);
            }
        }
        if (f.size() >= 7) {
            int awVer = 0;
            if (ParseIntStrict(f[6], awVer, 1, 9999)) {
                state.serverAwVer = awVer;
                state.awVerMismatch = (awCatalog.awVer > 0 && awVer != awCatalog.awVer);
            }
        }
        if (f.size() >= 8) {
            int wmVer = 0;
            if (ParseIntStrict(f[7], wmVer, 1, 9999)) {
                state.serverWmVer = wmVer;
                state.wmVerMismatch = (wmCatalog.wmVer > 0 && wmVer != wmCatalog.wmVer);
            }
        }
        if (f.size() >= 9) {
            int xpVer = 0;
            if (ParseIntStrict(f[8], xpVer, 1, 9999)) {
                state.serverXpVer = xpVer;
                state.xpVerMismatch = (xpCatalog.xpVer > 0 && xpVer != xpCatalog.xpVer);
            }
        }
        return ParseResult::Consumed;
    }

    if (type == "OPEN") {
        if (f.size() < 2) return ParseResult::ConsumedBad;
        if (f[1] == "buy") { state.openRequested = true; state.openTarget = PanelId::Buy; return ParseResult::Consumed; }
        if (f[1] == "ult") { state.openRequested = true; state.openTarget = PanelId::Ult; return ParseResult::Consumed; }
        if (f[1] == "aw")  { state.openRequested = true; state.openTarget = PanelId::Aw;  return ParseResult::Consumed; }
        if (f[1] == "xp")  { state.openRequested = true; state.openTarget = PanelId::Xp;  return ParseResult::Consumed; }
        if (f[1] == "wm" || f[1] == "fx" || f[1] == "record") {
            state.openRequested = true;
            state.openTarget = PanelId::Wm;
            state.openWmTab = (f[1] == "fx") ? 1 : (f[1] == "record" ? 2 : 0);
            return ParseResult::Consumed;
        }
        if (f[1] == "home") { state.openRequested = true; state.openTarget = PanelId::Home; return ParseResult::Consumed; }
        if (f[1] == "umenu") { state.openRequested = true; state.openTarget = PanelId::Universal; state.umenu.pendingOpenPage = "home"; return ParseResult::Consumed; }
        return ParseResult::ConsumedBad;
    }

    if (type == "UMH") {
        // UMH|<serverId>|<hashHex8>|<rawBytes>|<totalChunks>|<menuVer>|<flags>
        if (f.size() < 7) return ParseResult::ConsumedBad;
        const std::string srvId = SanitizeServerId(f[1]);
        if (srvId.empty() || srvId != f[1]) return ParseResult::ConsumedBad;
        if (!IsValidHex8(f[2])) return ParseResult::ConsumedBad;
        int rawBytes = 0, totalChunks = 0, menuVer = 0, mFlags = 0;
        if (!ParseIntStrict(f[3], rawBytes, 1, kUMaxRawBytes)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[4], totalChunks, 1, kUMaxChunks)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[5], menuVer, 1, 999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[6], mFlags, 0, 65535)) return ParseResult::ConsumedBad;

        const std::string lowHash = ToLowerHexAscii(f[2]);
        state.umenu.headerSeen = true;
        state.umenu.menuVer = menuVer;
        state.umenu.manifestFlags = static_cast<uint32_t>(mFlags);

        if (state.umenu.ready && state.umenu.serverId == srvId && state.umenu.hashHex == lowHash) {
            state.umenu.needsCacheLookup = false;
            state.umenu.transfer.Reset();
            return ParseResult::Consumed;
        }

        state.umenu.serverId = srvId;
        state.umenu.hashHex = lowHash;
        state.umenu.rawBytes = rawBytes;
        state.umenu.totalChunks = totalChunks;
        state.umenu.needsMissingPull = false;
        state.umenu.newlyAssembled = false;
        state.umenu.assembledRaw.clear();
        state.umenu.transfer.BeginTransfer(srvId, lowHash, rawBytes, totalChunks, menuVer, static_cast<uint32_t>(mFlags));
        state.umenu.needsCacheLookup = true;
        return ParseResult::Consumed;
    }

    if (type == "UMC") {
        // UMC|<hashHex8>|<chunkIdx>|<b64Payload>
        if (f.size() < 4) return ParseResult::ConsumedBad;
        if (!IsValidHex8(f[1])) return ParseResult::ConsumedBad;
        int idx = 0;
        if (!ParseIntStrict(f[2], idx, 0, kUMaxChunks - 1)) return ParseResult::ConsumedBad;
        if (!state.umenu.transfer.AcceptChunk(f[1], idx, f[3])) {
            return ParseResult::ConsumedBad;
        }
        if (state.umenu.transfer.IsComplete()) {
            UniversalMenu assembled;
            std::string rawDecoded, err;
            if (state.umenu.transfer.TryAssemble(assembled, rawDecoded, err)) {
                state.umenu.menu = std::move(assembled);
                state.umenu.assembledRaw = std::move(rawDecoded);
                state.umenu.ready = true;
                state.umenu.fromCache = false;
                state.umenu.newlyAssembled = true;
                state.umenu.needsMissingPull = false;
                state.umenu.transfer.Reset();
            } else {
                state.umenu.transfer.Reset();
                state.toast.active = true;
                state.toast.isError = true;
                state.toast.isWarn = false;
                state.toast.text = "通用菜单校验失败，请重试同步";
                state.toast.expireAt = nowSec + 3.5;
                return ParseResult::ConsumedBad;
            }
        }
        return ParseResult::Consumed;
    }

    if (type == "UMEND") {
        // UMEND|<hashHex8>
        if (f.size() < 2 || !IsValidHex8(f[1])) return ParseResult::ConsumedBad;
        if (state.umenu.transfer.inProgress
            && state.umenu.transfer.hashHex == ToLowerHexAscii(f[1])
            && !state.umenu.transfer.IsComplete()) {
            state.umenu.needsMissingPull = true;
        }
        return ParseResult::Consumed;
    }

    if (type == "UMV") {
        // UMV|<key>|<value>
        if (f.size() < 3) return ParseResult::ConsumedBad;
        if (!IsValidVarKeyStrict(f[1])) return ParseResult::ConsumedBad;
        std::string key(f[1]);
        std::string val = TruncateUtf8(f[2], 128);
        if (state.umenu.vars.count(key) == 0 && state.umenu.vars.size() >= kUMaxVars) {
            return ParseResult::ConsumedBad;
        }
        state.umenu.vars[std::move(key)] = val;
        if (!val.empty()) state.umenu.pendingGlyphTexts.push_back(std::move(val));
        return ParseResult::Consumed;
    }

    if (type == "UMVCLR") {
        state.umenu.vars.clear();
        return ParseResult::Consumed;
    }

    if (type == "UMA") {
        // UMA|<seq>|<level>|<text>
        if (f.size() < 4) return ParseResult::ConsumedBad;
        int seq = 0, level = 0;
        if (!ParseIntStrict(f[1], seq, 0, 999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], level, 0, 2)) return ParseResult::ConsumedBad;
        std::string msg = TruncateUtf8(f[3], 128);
        state.toast.active = true;
        state.toast.isError = (level == 2);
        state.toast.isWarn  = (level == 1);
        state.toast.text    = msg;
        state.toast.expireAt = nowSec + 3.5;
        if (!msg.empty()) state.umenu.pendingGlyphTexts.push_back(std::move(msg));
        return ParseResult::Consumed;
    }

    if (type == "UMOPEN") {
        // UMOPEN|<pageId>
        if (f.size() < 2) return ParseResult::ConsumedBad;
        state.openRequested = true;
        state.openTarget = PanelId::Universal;
        state.umenu.pendingOpenPage = std::string(f[1]);
        return ParseResult::Consumed;
    }

    if (type == "CLOSE") {
        if (f.size() < 2) return ParseResult::ConsumedBad;
        if (f[1] == "*" || f[1] == "buy" || f[1] == "ult" || f[1] == "aw" || f[1] == "wm" || f[1] == "xp" || f[1] == "umenu") {
            state.closeRequested = true;
            if (f[1] == "*") {
                state.pendingBuyLock = false; state.pendingUltLock = false;
                state.pendingAwLock = false; state.pendingWmLock = false;
                state.pendingXpLock = false;
            }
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

    if (type == "ULT") {
        // ULT|<seq>|<curGun>|<flags>|<28-char lims 0..3>|<28-char picks 0..2>
        if (f.size() < 6) return ParseResult::ConsumedBad;
        int seq = 0, curGun = -1, flags = 0;
        if (!ParseIntStrict(f[1], seq, 1, 999999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], curGun, -1, kUltGunCount - 1)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[3], flags, 0, 255)) return ParseResult::ConsumedBad;
        if (f[4].size() != kUltGunCount || f[5].size() != kUltGunCount) return ParseResult::ConsumedBad;

        int lims[kUltGunCount];
        int piks[kUltGunCount];
        for (int i = 0; i < kUltGunCount; ++i) {
            char lc = f[4][i];
            char pc = f[5][i];
            if (lc < '0' || lc > '3' || pc < '0' || pc > '2') return ParseResult::ConsumedBad;
            lims[i] = static_cast<int>(lc - '0') - 1; // '0'->-1, '1'->0, '2'->1, '3'->2
            piks[i] = static_cast<int>(pc - '0');
        }

        state.ult.valid = true;
        state.ult.seq = seq;
        state.ult.curGun = curGun;
        state.ult.flags = static_cast<uint32_t>(flags);
        for (int i = 0; i < kUltGunCount; ++i) {
            state.ult.limits[i] = lims[i];
            state.ult.picks[i] = piks[i];
        }
        return ParseResult::Consumed;
    }

    if (type == "AWH") {
        // AWH|<seq>|<curGun>|<collection>|<flags>|<28-char ranks 0..5>
        if (f.size() < 6) return ParseResult::ConsumedBad;
        int seq = 0, curGun = -1, coll = 0, flags = 0;
        if (!ParseIntStrict(f[1], seq, 1, 999999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], curGun, -1, kAwGunCount - 1)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[3], coll, 0, kAwGunCount)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[4], flags, 0, 255)) return ParseResult::ConsumedBad;
        if (f[5].size() != kAwGunCount) return ParseResult::ConsumedBad;

        int ranks[kAwGunCount];
        for (int i = 0; i < kAwGunCount; ++i) {
            char rc = f[5][i];
            if (rc < '0' || rc > '5') return ParseResult::ConsumedBad;
            ranks[i] = static_cast<int>(rc - '0');
        }

        state.aw.valid = true;
        state.aw.seq = seq;
        state.aw.curGun = curGun;
        state.aw.collection = coll;
        state.aw.flags = static_cast<uint32_t>(flags);
        for (int i = 0; i < kAwGunCount; ++i) {
            state.aw.ranks[i] = ranks[i];
        }
        return ParseResult::Consumed;
    }

    if (type == "AWX") {
        // AWX|<seq>|<0|1>|<14 comma-separated ax values>
        if (f.size() < 4) return ParseResult::ConsumedBad;
        int seq = 0, part = 0;
        if (!ParseIntStrict(f[1], seq, 1, 999999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], part, 0, 1)) return ParseResult::ConsumedBad;

        int vals[14];
        int count = 0;
        size_t start = 0;
        while (start <= f[3].size()) {
            size_t pos = f[3].find(',', start);
            std::string_view tok = (pos == std::string_view::npos)
                ? f[3].substr(start)
                : f[3].substr(start, pos - start);
            if (count >= 14) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(tok, vals[count], 0, 9999999)) return ParseResult::ConsumedBad;
            ++count;
            if (pos == std::string_view::npos) break;
            start = pos + 1;
        }
        if (count != 14) return ParseResult::ConsumedBad;

        const int base = part * 14;
        for (int i = 0; i < 14; ++i) {
            state.aw.ax[base + i] = vals[i];
        }
        if (part == 0) state.aw.hasPart0 = true;
        else state.aw.hasPart1 = true;
        state.aw.seq = seq;
        return ParseResult::Consumed;
    }

    if (type == "WMH") {
        // WMH|<seq>|<curGrp>|<flags>|<fxMode>|<fxCol>|<fxMask>|<modeFX>
        if (f.size() < 8) return ParseResult::ConsumedBad;
        int seq = 0, grp = -1, flags = 0, fxMode = 0, fxCol = 0, fxMask = 0, modeFx = 0;
        if (!ParseIntStrict(f[1], seq, 1, 999999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], grp, -1, kWmSkillCount - 1)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[3], flags, 0, 255)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[4], fxMode, 0, 3)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[5], fxCol, 0, 5)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[6], fxMask, 0, 524287)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[7], modeFx, 0, 7)) return ParseResult::ConsumedBad;
        state.wm.valid = true;
        state.wm.seq = seq;
        state.wm.curGroup = grp;
        state.wm.flags = static_cast<uint32_t>(flags);
        state.wm.fxMode = fxMode;
        state.wm.fxColor = fxCol;
        state.wm.fxMask = static_cast<uint32_t>(fxMask);
        state.wm.modeFx = static_cast<uint32_t>(modeFx);
        return ParseResult::Consumed;
    }

    if (type == "WML" || type == "WMP") {
        if (f.size() < 3) return ParseResult::ConsumedBad;
        int seq = 0;
        if (!ParseIntStrict(f[1], seq, 1, 999999999)) return ParseResult::ConsumedBad;
        int vals[kWmSkillCount];
        if (!ParseCommaInts(f[2], vals, kWmSkillCount, 0, type == "WML" ? 100 : 99)) return ParseResult::ConsumedBad;
        for (int i = 0; i < kWmSkillCount; ++i) {
            if (type == "WML") state.wm.lv[i] = vals[i];
            else state.wm.prog[i] = vals[i];
        }
        state.wm.seq = seq;
        return ParseResult::Consumed;
    }

    if (type == "WMR") {
        // WMR|<seq>|<total>|<cred>|<chain>|<best>|<multi>|<single>|<dps>|<fast>
        if (f.size() < 10) return ParseResult::ConsumedBad;
        int vals[9];
        for (int i = 0; i < 9; ++i) {
            if (!ParseIntStrict(f[1 + i], vals[i], 0, 999999999)) return ParseResult::ConsumedBad;
        }
        state.wm.seq = vals[0];
        state.wm.total = vals[1]; state.wm.credited = vals[2]; state.wm.chain = vals[3];
        state.wm.best = vals[4]; state.wm.topMulti = vals[5]; state.wm.single = vals[6];
        state.wm.dps = vals[7]; state.wm.fastest = vals[8];
        return ParseResult::Consumed;
    }

    if (type == "WMK") {
        if (f.size() < 4) return ParseResult::ConsumedBad;
        int seq = 0, part = 0, vals[14];
        if (!ParseIntStrict(f[1], seq, 1, 999999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], part, 0, 1)) return ParseResult::ConsumedBad;
        if (!ParseCommaInts(f[3], vals, 14, 0, 9999999)) return ParseResult::ConsumedBad;
        for (int i = 0; i < 14; ++i) state.wm.kills[part * 14 + i] = vals[i];
        state.wm.seq = seq;
        return ParseResult::Consumed;
    }

    if (type == "XP1") {
        // XP1|<seq>|<pres>|<lv>|<xp>|<need>|<pool>|<coins>|<kills>
        if (f.size() < 9) return ParseResult::ConsumedBad;
        int v[8];
        for (int i = 0; i < 8; ++i) {
            if (!ParseIntStrict(f[1 + i], v[i], 0, 999999999)) return ParseResult::ConsumedBad;
        }
        state.xp.valid = true;
        state.xp.seq = v[0];
        state.xp.prestige = v[1];
        state.xp.level = v[2];
        state.xp.xp = v[3];
        state.xp.need = v[4] > 0 ? v[4] : 1;
        state.xp.pool = v[5];
        state.xp.coins = v[6];
        state.xp.totalKills = v[7];
        return ParseResult::Consumed;
    }

    if (type == "XP2") {
        // XP2|<seq>|<umsk>|<emsk>|<hp>|<ap>|<flags>|<aura>|<gear>
        if (f.size() < 9) return ParseResult::ConsumedBad;
        int v[8];
        for (int i = 0; i < 8; ++i) {
            if (!ParseIntStrict(f[1 + i], v[i], 0, 999999999)) return ParseResult::ConsumedBad;
        }
        state.xp.valid = true;
        state.xp.seq = v[0];
        state.xp.unlockedMask = static_cast<uint32_t>(v[1]);
        state.xp.enabledMask = static_cast<uint32_t>(v[2]);
        state.xp.hpTier = v[3] > 8 ? 8 : v[3];
        state.xp.apTier = v[4] > 8 ? 8 : v[4];
        state.xp.flags = static_cast<uint32_t>(v[5]);
        state.xp.auraStyle = v[6] > 6 ? 0 : v[6];
        state.xp.gearStyle = v[7] > 2 ? 1 : v[7];
        return ParseResult::Consumed;
    }

    if (type == "FM1") {
        // FM1|<seq>|<mode>|<ready>|<tuned>|<pct>|<optMask>|<tuneMask>|<disLo>|<disHi>
        if (f.size() < 10) return ParseResult::ConsumedBad;
        int v[9];
        for (int i = 0; i < 9; ++i) {
            if (!ParseIntStrict(f[1 + i], v[i], 0, 999999999)) return ParseResult::ConsumedBad;
        }
        state.farm.valid = true;
        state.farm.seq = v[0];
        state.farm.mode = v[1] > 3 ? 0 : v[1];
        state.farm.ready = v[2] != 0;
        state.farm.tuned = v[3] != 0;
        state.farm.farmPct = v[4];
        state.farm.optMask = static_cast<uint32_t>(v[5]);
        state.farm.tuneMask = static_cast<uint32_t>(v[6]);
        state.farm.disLo = static_cast<uint32_t>(v[7]);
        state.farm.disHi = static_cast<uint32_t>(v[8]);
        return ParseResult::Consumed;
    }

    if (type == "FM2") {
        // FM2|<seq>|<live>|<cap>|<tracked>|<world>|<bosses>|<chaos>|<blood>|<paused>|<pSp>|<pPr>|<pUp>|<pkMs>|<entCur>|<entMax>
        if (f.size() < 16) return ParseResult::ConsumedBad;
        int v[15];
        for (int i = 0; i < 15; ++i) {
            if (!ParseIntStrict(f[1 + i], v[i], 0, 999999999)) return ParseResult::ConsumedBad;
        }
        state.farm.valid = true;
        state.farm.seq = v[0];
        state.farm.live = v[1]; state.farm.cap = v[2]; state.farm.tracked = v[3];
        state.farm.world = v[4]; state.farm.bosses = v[5]; state.farm.chaos = v[6];
        state.farm.blood = v[7] != 0; state.farm.paused = v[8] != 0;
        state.farm.perSpawn = v[9]; state.farm.perProbe = v[10]; state.farm.perUpdate = v[11];
        state.farm.peakMs = v[12]; state.farm.entCur = v[13]; state.farm.entMax = v[14];
        return ParseResult::Consumed;
    }

    if (type == "PLRS") {
        // PLRS|<seq>
        if (f.size() < 2) return ParseResult::ConsumedBad;
        int seq = 0;
        if (!ParseIntStrict(f[1], seq, 0, 999999999)) return ParseResult::ConsumedBad;
        state.farm.onlinePlayersSeq = seq;
        state.farm.onlinePlayers.clear();
        return ParseResult::Consumed;
    }

    if (type == "PLR") {
        // PLR|<slot>|<name>
        if (f.size() < 3) return ParseResult::ConsumedBad;
        int slot = 0;
        if (!ParseIntStrict(f[1], slot, 1, 32)) return ParseResult::ConsumedBad;
        if (state.farm.onlinePlayers.size() < 32) {
            FarmSnapshot::OnlinePlayer pl;
            pl.slot = slot;
            pl.name = std::string(f[2]);
            if (!pl.name.empty()) {
                state.umenu.pendingGlyphTexts.push_back(pl.name);
            }
            state.farm.onlinePlayers.push_back(std::move(pl));
        }
        return ParseResult::Consumed;
    }

    if (type == "ADM1") {
        // ADM1|<seq>|<slot>|<pres>|<lv>|<coins>|<money>|<hpTier>|<apTier>
        if (f.size() < 9) return ParseResult::ConsumedBad;
        int v[8];
        for (int i = 0; i < 8; ++i) {
            if (!ParseIntStrict(f[1 + i], v[i], 0, 999999999)) return ParseResult::ConsumedBad;
        }
        if (v[1] == 0) {
            state.farm.target = FarmSnapshot::AdminTargetSnapshot{};
            return ParseResult::Consumed;
        }
        if (v[1] > 32) return ParseResult::ConsumedBad;
        if (state.farm.target.slot != v[1]) {
            state.farm.target = FarmSnapshot::AdminTargetSnapshot{};
        }
        state.farm.target.valid = true;
        state.farm.target.seq = v[0];
        state.farm.target.slot = v[1];
        state.farm.target.prestige = v[2];
        state.farm.target.level = v[3] < 1 ? 1 : v[3];
        state.farm.target.coins = v[4];
        state.farm.target.money = v[5];
        state.farm.target.hpTier = v[6] > 8 ? 8 : v[6];
        state.farm.target.apTier = v[7] > 8 ? 8 : v[7];
        return ParseResult::Consumed;
    }

    if (type == "ADMW") {
        // ADMW|<seq>|<slot>|<lv0,...,lv17>
        if (f.size() < 4) return ParseResult::ConsumedBad;
        int seq = 0, slot = 0;
        if (!ParseIntStrict(f[1], seq, 1, 999999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], slot, 1, 32)) return ParseResult::ConsumedBad;
        int lvs[kWmSkillCount];
        if (!ParseCommaInts(f[3], lvs, kWmSkillCount, 0, 100)) return ParseResult::ConsumedBad;
        if (state.farm.target.slot != slot) {
            state.farm.target = FarmSnapshot::AdminTargetSnapshot{};
            state.farm.target.slot = slot;
        }
        state.farm.target.hasWm = true;
        state.farm.target.seq = seq;
        for (int i = 0; i < kWmSkillCount; ++i) state.farm.target.wmLv[i] = lvs[i];
        return ParseResult::Consumed;
    }

    if (type == "ADMA") {
        // ADMA|<seq>|<slot>|<28-char ranks 0..5>
        if (f.size() < 4) return ParseResult::ConsumedBad;
        int seq = 0, slot = 0;
        if (!ParseIntStrict(f[1], seq, 1, 999999999)) return ParseResult::ConsumedBad;
        if (!ParseIntStrict(f[2], slot, 1, 32)) return ParseResult::ConsumedBad;
        if (f[3].size() != kAwGunCount) return ParseResult::ConsumedBad;
        int rnks[kAwGunCount];
        for (int i = 0; i < kAwGunCount; ++i) {
            char ch = f[3][i];
            if (ch < '0' || ch > '5') return ParseResult::ConsumedBad;
            rnks[i] = ch - '0';
        }
        if (state.farm.target.slot != slot) {
            state.farm.target = FarmSnapshot::AdminTargetSnapshot{};
            state.farm.target.slot = slot;
        }
        state.farm.target.hasAw = true;
        state.farm.target.seq = seq;
        for (int i = 0; i < kAwGunCount; ++i) state.farm.target.awRank[i] = rnks[i];
        return ParseResult::Consumed;
    }

    if (type == "ACK") {
        if (f.size() < 5) return ParseResult::ConsumedBad;
        if (f[1] == "padm") {
            int seq = 0, code = 0, val = 0;
            if (!ParseIntStrict(f[2], seq, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[3], code, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[4], val, 0, 255)) return ParseResult::ConsumedBad;
            SetPadmToast(state, code, nowSec);
            return ParseResult::Consumed;
        }
        if (f[1] == "farm") {
            int seq = 0, code = 0, val = 0;
            if (!ParseIntStrict(f[2], seq, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[3], code, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[4], val, 0, 255)) return ParseResult::ConsumedBad;
            state.pendingFarmLock = false;
            SetFarmToast(state, code, nowSec);
            return ParseResult::Consumed;
        }
        if (f[1] == "xp") {
            int seq = 0, code = 0, val = 0;
            if (!ParseIntStrict(f[2], seq, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[3], code, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[4], val, 0, 255)) return ParseResult::ConsumedBad;
            state.pendingXpLock = false;
            state.lastXpAckSeq = seq;
            state.lastXpAckCode = code;
            SetXpToast(state, code, nowSec);
            return ParseResult::Consumed;
        }
        if (f[1] == "wm") {
            int seq = 0, code = 0, val = 0;
            if (!ParseIntStrict(f[2], seq, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[3], code, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[4], val, 0, 255)) return ParseResult::ConsumedBad;
            state.pendingWmLock = false;
            state.lastWmAckSeq = seq;
            state.lastWmAckCode = code;
            SetWmToast(state, code, nowSec);
            return ParseResult::Consumed;
        }
        if (f[1] == "aw") {
            int seq = 0, code = 0, val = 0;
            if (!ParseIntStrict(f[2], seq, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[3], code, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[4], val, 0, 255)) return ParseResult::ConsumedBad;

            state.pendingAwLock = false;
            state.lastAwAckSeq = seq;
            state.lastAwAckCode = code;
            SetAwToast(state, code, nowSec);
            return ParseResult::Consumed;
        }
        if (f.size() < 6) return ParseResult::ConsumedBad;
        if (f[1] == "buy") {
            int seq = 0, code = 0, itemIdx = 0, money = 0;
            if (!ParseIntStrict(f[2], seq, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[3], code, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[4], itemIdx, 0, 99)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[5], money, 0, 999999999)) return ParseResult::ConsumedBad;

            state.pendingBuyLock = false;
            state.lastAckSeq = seq;
            state.lastAckCode = code;
            state.lastAckIdx = itemIdx;
            if (state.buy.valid) state.buy.money = money;
            SetBuyToast(state, code, itemIdx, catalog, nowSec);
            return ParseResult::Consumed;
        }
        if (f[1] == "ult") {
            int seq = 0, code = 0, gunIdx = 0, slot = 0;
            if (!ParseIntStrict(f[2], seq, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[3], code, 0, 255)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[4], gunIdx, 0, kUltGunCount)) return ParseResult::ConsumedBad;
            if (!ParseIntStrict(f[5], slot, 0, 9)) return ParseResult::ConsumedBad;

            state.pendingUltLock = false;
            state.lastUltAckSeq = seq;
            state.lastUltAckCode = code;
            SetUltToast(state, code, gunIdx, slot, ultCatalog, nowSec);
            return ParseResult::Consumed;
        }
        return ParseResult::ConsumedBad;
    }

    return ParseResult::ConsumedBad;
}

ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              const UltCatalog& ultCatalog,
                              const AwCatalog& awCatalog,
                              const WmCatalog& wmCatalog,
                              AppState& state,
                              double nowSec) {
    static const XpCatalog kEmptyXp;
    return HandleWireMessage(raw, catalog, ultCatalog, awCatalog, wmCatalog, kEmptyXp, state, nowSec);
}

ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              const UltCatalog& ultCatalog,
                              const AwCatalog& awCatalog,
                              AppState& state,
                              double nowSec) {
    static const WmCatalog kEmptyWm;
    static const XpCatalog kEmptyXp;
    return HandleWireMessage(raw, catalog, ultCatalog, awCatalog, kEmptyWm, kEmptyXp, state, nowSec);
}

ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              const UltCatalog& ultCatalog,
                              AppState& state,
                              double nowSec) {
    static const AwCatalog kEmptyAw;
    static const WmCatalog kEmptyWm;
    static const XpCatalog kEmptyXp;
    return HandleWireMessage(raw, catalog, ultCatalog, kEmptyAw, kEmptyWm, kEmptyXp, state, nowSec);
}

ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              AppState& state,
                              double nowSec) {
    static const UltCatalog kEmptyUlt;
    static const AwCatalog kEmptyAw;
    static const WmCatalog kEmptyWm;
    static const XpCatalog kEmptyXp;
    return HandleWireMessage(raw, catalog, kEmptyUlt, kEmptyAw, kEmptyWm, kEmptyXp, state, nowSec);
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

std::string EncodeUltCmd(int gunIdx, int slot) {
    if (gunIdx < 0 || gunIdx >= kUltGunCount) return {};
    bool validSlot = (slot >= 0 && slot <= 2) || slot == kUltSlotAuto;
    if (!validSlot) return {};
    return ".in4_cmd ult " + std::to_string(gunIdx) + " " + std::to_string(slot);
}

std::string EncodeAwCmd(int action, int arg) {
    if (action == 1 || action == 2) {
        return ".in4_cmd aw " + std::to_string(action) + " 0";
    }
    if (action == 3 && arg >= 1 && arg <= 3) {
        return ".in4_cmd aw 3 " + std::to_string(arg);
    }
    return {};
}

std::string EncodeWmCmd(int action, int arg) {
    bool valid = (action >= 1 && action <= 3) || action == 8
              || (action == 4 && arg >= 0 && arg <= 3)
              || (action == 5 && arg >= 0 && arg <= 5)
              || (action == 6 && arg >= 0 && arg <= 18)
              || (action == 7 && arg >= 0 && arg <= 2);
    if (!valid) return {};
    return ".in4_cmd wm " + std::to_string(action) + " " + std::to_string(arg);
}

std::string EncodeXpCmd(int action, int arg) {
    bool valid = (action >= 1 && action <= 3) || (action >= 6 && action <= 8)
              || ((action == 4 || action == 5) && arg >= 0 && arg < kXpSkillCount)
              || (action == 9 && arg >= 0 && arg <= 2)
              || (action == 10 && arg >= 0 && arg <= 6);
    if (!valid) return {};
    return ".in4_cmd xp " + std::to_string(action) + " " + std::to_string(arg);
}

std::string EncodeFarmCmd(int action, int arg) {
    bool valid = (action == 1 && arg >= 0 && arg <= 3)
              || (action == 2 && arg >= 0 && arg < 15)
              || (action == 3 && arg >= 0 && arg < 7)
              || (action == 4 && arg >= 80 && arg <= 120)
              || (action == 5 || action == 6 || action == 8 || action == 9)
              || (action == 7 && arg >= 1 && arg <= 50);
    if (!valid) return {};
    return ".in4_cmd farm " + std::to_string(action) + " " + std::to_string(arg);
}

std::string EncodePadmInspect(int slot) {
    if (slot < 0 || slot > 32) return {};
    return ".in4_cmd padm inspect " + std::to_string(slot);
}

std::string EncodePadmXpSet(int slot, int level, int prestige) {
    if (slot < 1 || slot > 32 || level < 1 || level > 99999999 || prestige < 0 || prestige > 999999) return {};
    return ".in4_cmd padm xp_set " + std::to_string(slot) + " " + std::to_string(level) + " " + std::to_string(prestige);
}

std::string EncodePadmXpAdd(int slot, int amount) {
    if (slot < 1 || slot > 32 || amount < 1 || amount > 99999999) return {};
    return ".in4_cmd padm xp_add " + std::to_string(slot) + " " + std::to_string(amount);
}

std::string EncodePadmCoinSet(int slot, int coins) {
    if (slot < 1 || slot > 32 || coins < 0 || coins > 999999) return {};
    return ".in4_cmd padm coin_set " + std::to_string(slot) + " " + std::to_string(coins);
}

std::string EncodePadmCoinAdd(int slot, int delta) {
    if (slot < 1 || slot > 32 || delta == 0 || delta < -999999 || delta > 999999) return {};
    return ".in4_cmd padm coin_add " + std::to_string(slot) + " " + std::to_string(delta);
}

std::string EncodePadmXpReset(int slot) {
    if (slot < 1 || slot > 32) return {};
    return ".in4_cmd padm xp_reset " + std::to_string(slot);
}

std::string EncodePadmMoneySet(int slot, int amount) {
    if (slot < 1 || slot > 32 || amount < 0 || amount > 999999999) return {};
    return ".in4_cmd padm money_set " + std::to_string(slot) + " " + std::to_string(amount);
}

std::string EncodePadmMoneyAdd(int slot, int amount) {
    if (slot < 0 || slot > 32 || amount < 1 || amount > 999999999) return {};
    return ".in4_cmd padm money_add " + std::to_string(slot) + " " + std::to_string(amount);
}

std::string EncodePadmWmSet(int slot, int grp, int level) {
    if (slot < 0 || slot > 32 || grp < 0 || grp > kWmSkillCount || level < 0 || level > 100) return {};
    return ".in4_cmd padm wm_set " + std::to_string(slot) + " " + std::to_string(grp) + " " + std::to_string(level);
}

std::string EncodePadmAwSet(int slot, int gunIdx, int rank) {
    if (slot < 0 || slot > 32 || gunIdx < -1 || gunIdx >= kAwGunCount || rank < 0 || rank > 5) return {};
    return ".in4_cmd padm aw_set " + std::to_string(slot) + " " + std::to_string(gunIdx) + " " + std::to_string(rank);
}

std::string EncodePadmUltOp(int slot, int subOp) {
    if (slot < 0 || slot > 32 || subOp < 1 || subOp > 8) return {};
    return ".in4_cmd padm ult_op " + std::to_string(slot) + " " + std::to_string(subOp);
}

std::string EncodePadmHeal(int slot) {
    if (slot < 0 || slot > 32) return {};
    return ".in4_cmd padm heal " + std::to_string(slot);
}

std::string EncodeSyncCmd(std::string_view scope) {
    if (scope != "buy" && scope != "ult" && scope != "aw" && scope != "wm" && scope != "xp" && scope != "farm" && scope != "all") return {};
    return ".in4_cmd sync " + std::string(scope);
}

std::string EncodeUcmdHit(std::string_view hashHex) {
    if (!IsValidHex8(hashHex)) return {};
    return ".in4_ucmd hit " + ToLowerHexAscii(hashHex);
}

std::string EncodeUcmdPull(std::string_view hashHex, int startChunk) {
    if (!IsValidHex8(hashHex) || startChunk < 0 || startChunk >= kUMaxChunks) return {};
    return ".in4_ucmd pull " + ToLowerHexAscii(hashHex) + " " + std::to_string(startChunk);
}

std::string EncodeUcmdAct(std::string_view actionId, std::string_view arg) {
    std::string raw = "act:" + std::string(actionId);
    if (!arg.empty()) {
        raw.push_back(' ');
        raw.append(arg);
    }
    auto res = ValidateUniversalCommand(raw);
    return res.allowed ? res.sanitizedCmd : std::string{};
}

std::string EncodeUcmdSync() {
    return ".in4_ucmd sync";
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

const char* UltAckCodeToText(int code) noexcept {
    switch (code) {
        case kUltAckOk:      return "大招已装备";
        case kUltAckLocked:  return "尚未解锁该大招（需要 1觉 / 3觉 / 5觉）";
        case kUltAckBusy:    return "大招释放期间不可切换";
        case kUltAckBadArgs: return "无效的大招参数";
        case kUltAckAutoOn:  return "已开启自动装备最高档大招";
        case kUltAckAutoOff: return "已关闭自动装备最高档大招";
        case kUltAckRateLim: return "操作过快，请稍后再试";
        default:             return "未知大招返回状态";
    }
}

const char* AwAckCodeToText(int code) noexcept {
    switch (code) {
        case kAwAckHudOn:   return "已开启觉醒面板 HUD";
        case kAwAckHudOff:  return "已关闭觉醒面板 HUD";
        case kAwAckFxOn:    return "已开启个人弹道特效";
        case kAwAckFxOff:   return "已关闭个人弹道特效";
        case kAwAckModeR1:  return "大招触发模式: 单击 R";
        case kAwAckModeR2:  return "大招触发模式: 双击 R (默认)";
        case kAwAckModeR3:  return "大招触发模式: 长按 R";
        case kAwAckBadArgs: return "无效的觉醒设置参数";
        case kAwAckRateLim: return "操作过快，请稍后再试";
        default:            return "未知觉醒返回状态";
    }
}

const char* WmAckCodeToText(int code) noexcept {
    switch (code) {
        case kWmAckPanelOn:  return "已开启武器专精面板 HUD";
        case kWmAckPanelOff: return "已关闭武器专精面板 HUD";
        case kWmAckFeedOn:   return "已开启击杀与连杀提示";
        case kWmAckFeedOff:  return "已关闭击杀与连杀提示";
        case kWmAckFxOn:     return "已开启个人特效总开关";
        case kWmAckFxOff:    return "已关闭个人特效总开关";
        case kWmAckModeSet:  return "已切换特效档位";
        case kWmAckSkinSet:  return "已切换五觉光环外观";
        case kWmAckMaskFlip: return "已更新特效显示项";
        case kWmAckReset:    return "已恢复默认特效设置";
        case kWmAckBadArgs:  return "无效的专精/特效参数";
        case kWmAckRateLim:  return "操作过快，请稍后再试";
        default:             return "未知专精返回状态";
    }
}

const char* XpAckCodeToText(int code) noexcept {
    switch (code) {
        case kXpAckPrestiged: return "转生成功！已获得 1 枚转生币与永久 +15% 经验";
        case kXpAckNeedLv:    return "需达到 301 级方可转生";
        case kXpAckHpUp:      return "血量上限已强化 +25";
        case kXpAckApUp:      return "护甲上限已强化 +25";
        case kXpAckSkUnlock:  return "已永久解锁该转生技能";
        case kXpAckSkToggle:  return "已切换转生技能开关";
        case kXpAckNoCoins:   return "转生币不足（每转生 1 次获赠 1 枚）";
        case kXpAckMaxTier:   return "已达最大强化上限 (300)";
        case kXpAckNeedP1:    return "需先完成至少 1 次转生 (P1+)";
        case kXpAckCosSet:    return "已更新外观/显示设置";
        case kXpAckBadArgs:   return "无效的经验/转生参数";
        case kXpAckRateLim:   return "操作过快，请稍后再试";
        default:              return "未知经验返回状态";
    }
}

const char* FarmAckCodeToText(int code) noexcept {
    switch (code) {
        case kFmAckMode:   return "已切换怪潮模式";
        case kFmAckOpt:    return "已切换玩法开关（新刷怪生效）";
        case kFmAckTune:   return "已切换难度参数";
        case kFmAckPct:    return "已调整全局难度系数";
        case kFmAckTuned:  return "已切换新版动态难度 / 旧版伤害";
        case kFmAckReset:  return "已恢复推荐难度设置";
        case kFmAckTrait:  return "已切换词条开关";
        case kFmAckClear:  return "已执行清场操作";
        case kFmAckFunReq: return "请先在玩法开关中启用「娱乐词条」";
        case kFmAckBad:    return "无权限或无效的管理参数";
        case kFmAckRL:     return "操作过快，请稍后再试";
        default:           return "未知管理返回状态";
    }
}

const char* PadmAckCodeToText(int code) noexcept {
    switch (code) {
        case kPadmAckXpSet:   return "已调整玩家等级与转生（实时生效）";
        case kPadmAckXpAdd:   return "已向玩家发放经验（实时生效）";
        case kPadmAckCoin:    return "已调整玩家转生币（实时生效）";
        case kPadmAckXpReset: return "已重置玩家等级/转生/技能/转生币";
        case kPadmAckMoney:   return "已调整玩家金币/发放红包（实时生效）";
        case kPadmAckWm:      return "已更新武器专精等级（实时生效）";
        case kPadmAckAw:      return "已更新武器觉醒阶段（实时生效）";
        case kPadmAckUlt:     return "已执行大招/特效管理操作";
        case kPadmAckHeal:    return "已恢复目标玩家满血满甲";
        case kPadmAckBad:     return "无权限、目标离线或参数无效";
        case kPadmAckRL:      return "操作过快，请稍后再试";
        default:              return "未知玩家管理返回状态";
    }
}

} // namespace in4
