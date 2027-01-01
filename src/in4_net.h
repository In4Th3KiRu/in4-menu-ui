#pragma once
#include "in4_state.h"
#include <string>
#include <string_view>

namespace in4 {

enum class ParseResult {
    Ignored,       // Not \x01IN4| prefix (caller MUST pass through unchanged!)
    Consumed,      // Valid \x01IN4| packet processed
    ConsumedBad,   // \x01IN4| prefix matched, malformed payload (still swallowed)
};

std::string TruncateUtf8(std::string_view input, size_t maxBytes);
bool IsIn4WireMessage(std::string_view raw) noexcept;

ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              const UltCatalog& ultCatalog,
                              const AwCatalog& awCatalog,
                              const WmCatalog& wmCatalog,
                              const XpCatalog& xpCatalog,
                              AppState& state,
                              double nowSec);

// Convenience overloads
ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              const UltCatalog& ultCatalog,
                              const AwCatalog& awCatalog,
                              const WmCatalog& wmCatalog,
                              AppState& state,
                              double nowSec);

ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              const UltCatalog& ultCatalog,
                              const AwCatalog& awCatalog,
                              AppState& state,
                              double nowSec);

ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              const UltCatalog& ultCatalog,
                              AppState& state,
                              double nowSec);

ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              AppState& state,
                              double nowSec);

std::string EncodeHelloCmd(bool enable, int clientVer = kExpectedProto);
std::string EncodeBuyCmd(int itemIdx, int clientSeq = 0);
std::string EncodeUltCmd(int gunIdx, int slot);
std::string EncodeAwCmd(int action, int arg = 0);
std::string EncodeWmCmd(int action, int arg = 0);
std::string EncodeXpCmd(int action, int arg = 0);
std::string EncodeFarmCmd(int action, int arg = 0);
std::string EncodePadmInspect(int slot);
std::string EncodePadmXpSet(int slot, int level, int prestige);
std::string EncodePadmXpAdd(int slot, int amount);
std::string EncodePadmCoinSet(int slot, int coins);
std::string EncodePadmCoinAdd(int slot, int delta);
std::string EncodePadmXpReset(int slot);
std::string EncodePadmMoneySet(int slot, int amount);
std::string EncodePadmMoneyAdd(int slot, int amount);
std::string EncodePadmWmSet(int slot, int grp, int level);
std::string EncodePadmAwSet(int slot, int gunIdx, int rank);
std::string EncodePadmUltOp(int slot, int subOp);
std::string EncodePadmHeal(int slot);
std::string EncodeSyncCmd(std::string_view scope);

std::string EncodeUcmdHit(std::string_view hashHex);
std::string EncodeUcmdPull(std::string_view hashHex, int startChunk = 0);
std::string EncodeUcmdAct(std::string_view actionId, std::string_view arg = {});
std::string EncodeUcmdSync();

const char* AckCodeToText(int code) noexcept;
const char* UltAckCodeToText(int code) noexcept;
const char* AwAckCodeToText(int code) noexcept;
const char* WmAckCodeToText(int code) noexcept;
const char* XpAckCodeToText(int code) noexcept;
const char* FarmAckCodeToText(int code) noexcept;
const char* PadmAckCodeToText(int code) noexcept;

} // namespace in4
