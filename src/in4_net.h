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

// Truncates UTF-8 string to at most maxBytes without splitting a multi-byte sequence.
std::string TruncateUtf8(std::string_view input, size_t maxBytes);

// Checks exact prefix "\x01IN4|". Never touches "\x01SDIV|" or ordinary messages.
bool IsIn4WireMessage(std::string_view raw) noexcept;

// Parses one incoming TextMsg string and updates AppState.
ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              const UltCatalog& ultCatalog,
                              const AwCatalog& awCatalog,
                              AppState& state,
                              double nowSec);

// Convenience overloads for callers/tests without full catalogs.
ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              const UltCatalog& ultCatalog,
                              AppState& state,
                              double nowSec);

ParseResult HandleWireMessage(std::string_view raw,
                              const ShopCatalog& catalog,
                              AppState& state,
                              double nowSec);

// Encodes client-to-server console commands (ASCII only, safe with CCommand).
std::string EncodeHelloCmd(bool enable, int clientVer = kExpectedProto);
std::string EncodeBuyCmd(int itemIdx, int clientSeq = 0);
std::string EncodeUltCmd(int gunIdx, int slot);
std::string EncodeAwCmd(int action, int arg = 0);
std::string EncodeSyncCmd(std::string_view scope);

// Maps ACK codes to concise Chinese status text for the UI toast bar.
const char* AckCodeToText(int code) noexcept;
const char* UltAckCodeToText(int code) noexcept;
const char* AwAckCodeToText(int code) noexcept;

} // namespace in4
