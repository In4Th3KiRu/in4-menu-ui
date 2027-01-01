#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace in4 {

enum class ShowMenuColor {
    Default = 0,
    Red     = 1,
    Yellow  = 2,
    White   = 3,
    Dim     = 4,
};

struct ShowMenuLine {
    int slot = 0;                // 1..10 (10 represents key '0')
    bool selectable = false;
    ShowMenuColor color = ShowMenuColor::Default;
    std::string text;
    std::string rightText;
};

struct ShowMenuState {
    bool active = false;
    uint16_t validSlots = 0;
    double expireAt = 0.0;       // 0.0 = no timeout
    std::string title;
    std::vector<ShowMenuLine> lines;
    std::string pendingRaw;
    std::vector<std::string> pendingGlyphTexts;

    void Reset();
    bool IsSlotValid(int slot) const noexcept;
    bool IsExpired(double nowSec) const noexcept;
};

// Decodes a GoldSrc `ShowMenu` user message payload:
//   [0..1] uint16 LE bitsValidSlots
//   [2]    int8      displayTime (-1/0 = infinite)
//   [3]    uint8     needMore (1 = append next chunk)
//   [4..]  char[]    NUL-terminated UTF-8/ASCII text chunk
// Returns true if the packet was structurally valid.
bool HandleShowMenuPacket(const uint8_t* data, size_t size, ShowMenuState& state, double nowSec);

// Encodes `menuselect <slot>` for slot 1..10 (empty string if out of range).
std::string EncodeMenuSelectCmd(int slot);

} // namespace in4
