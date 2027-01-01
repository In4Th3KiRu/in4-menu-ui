#include "in4_showmenu.h"
#include <cctype>
#include <cstring>

namespace in4 {

namespace {

constexpr size_t kMaxShowMenuBytes = 4096;

std::string TrimSpaces(std::string_view s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return std::string(s.substr(a, b - a));
}

void ParseGoldSrcLine(std::string_view rawLine,
                      ShowMenuColor& carryColor,
                      std::string& outLeft,
                      std::string& outRight,
                      ShowMenuColor& outColor) {
    outLeft.clear();
    outRight.clear();
    outColor = carryColor;
    bool hasColorForLine = false;
    bool inRight = false;

    for (size_t i = 0; i < rawLine.size(); ++i) {
        char c = rawLine[i];
        if (c == '\\' && i + 1 < rawLine.size()) {
            char code = rawLine[i + 1];
            if (code == 'r' || code == 'y' || code == 'w' || code == 'd') {
                ShowMenuColor next = ShowMenuColor::White;
                if (code == 'r') next = ShowMenuColor::Red;
                else if (code == 'y') next = ShowMenuColor::Yellow;
                else if (code == 'd') next = ShowMenuColor::Dim;
                carryColor = next;
                if (!hasColorForLine && outLeft.empty()) {
                    outColor = next;
                    hasColorForLine = true;
                }
                ++i;
                continue;
            }
            if (code == 'R') {
                inRight = true;
                ++i;
                continue;
            }
        }
        if (c == '\r') continue;
        if (inRight) outRight.push_back(c);
        else outLeft.push_back(c);
    }
    outLeft = TrimSpaces(outLeft);
    outRight = TrimSpaces(outRight);
}

// Detects leading numbered slot: "1. text", "1: text", "1) text", "[1] text", "0. Exit" -> slot 10.
bool ExtractSlotPrefix(std::string& leftText, int& outSlot) {
    outSlot = 0;
    if (leftText.size() < 2) return false;

    size_t pos = 0;
    bool bracketed = false;
    if (leftText[0] == '[' && leftText.size() >= 3 && std::isdigit(static_cast<unsigned char>(leftText[1])) && leftText[2] == ']') {
        bracketed = true;
        pos = 1;
    } else if (!std::isdigit(static_cast<unsigned char>(leftText[0]))) {
        return false;
    }

    int digit = leftText[pos] - '0';
    size_t after = bracketed ? 3 : 1;
    if (!bracketed) {
        if (after >= leftText.size()) return false;
        char sep = leftText[after];
        if (sep != '.' && sep != ':' && sep != ')') return false;
        ++after;
    }
    outSlot = (digit == 0) ? 10 : digit;
    leftText = TrimSpaces(std::string_view(leftText).substr(after));
    return true;
}

void CompileShowMenuText(std::string_view raw, ShowMenuState& state) {
    state.title.clear();
    state.lines.clear();

    ShowMenuColor carryColor = ShowMenuColor::White;
    bool seenOption = false;
    size_t start = 0;

    while (start <= raw.size()) {
        size_t end = raw.find('\n', start);
        std::string_view rawLine = (end == std::string_view::npos)
            ? raw.substr(start)
            : raw.substr(start, end - start);
        start = (end == std::string_view::npos) ? (raw.size() + 1) : (end + 1);

        std::string left, right;
        ShowMenuColor col = ShowMenuColor::White;
        ParseGoldSrcLine(rawLine, carryColor, left, right, col);
        if (left.empty() && right.empty()) continue;

        int slot = 0;
        const bool isOpt = ExtractSlotPrefix(left, slot);
        if (!isOpt && !seenOption && state.title.empty() && !left.empty()) {
            state.title = left;
            state.pendingGlyphTexts.push_back(state.title);
            continue;
        }
        if (isOpt) seenOption = true;

        ShowMenuLine ln;
        ln.slot = slot;
        ln.selectable = isOpt && state.IsSlotValid(slot);
        ln.color = col;
        ln.text = left;
        ln.rightText = right;
        if (!ln.text.empty()) state.pendingGlyphTexts.push_back(ln.text);
        if (!ln.rightText.empty()) state.pendingGlyphTexts.push_back(ln.rightText);
        state.lines.push_back(std::move(ln));
    }

    if (state.title.empty()) {
        state.title = "服务器菜单";
    }
}

} // namespace

void ShowMenuState::Reset() {
    active = false;
    validSlots = 0;
    expireAt = 0.0;
    title.clear();
    lines.clear();
    pendingRaw.clear();
    pendingGlyphTexts.clear();
}

bool ShowMenuState::IsSlotValid(int slot) const noexcept {
    if (slot < 1 || slot > 10) return false;
    return (validSlots & (1u << (slot - 1))) != 0;
}

bool ShowMenuState::IsExpired(double nowSec) const noexcept {
    return active && expireAt > 0.0 && nowSec >= expireAt;
}

bool HandleShowMenuPacket(const uint8_t* data, size_t size, ShowMenuState& state, double nowSec) {
    if (!data || size < 4) return false;

    const uint16_t bits = static_cast<uint16_t>(data[0]) | (static_cast<uint16_t>(data[1]) << 8);
    const int8_t displayTime = static_cast<int8_t>(data[2]);
    const uint8_t needMore = data[3];

    const char* textPtr = reinterpret_cast<const char*>(data + 4);
    const size_t maxText = size - 4;
    const size_t textLen = strnlen(textPtr, maxText);
    const std::string_view chunk(textPtr, textLen);

    if (state.pendingRaw.size() + chunk.size() <= kMaxShowMenuBytes) {
        state.pendingRaw.append(chunk.data(), chunk.size());
    } else {
        const size_t room = (kMaxShowMenuBytes > state.pendingRaw.size()) ? (kMaxShowMenuBytes - state.pendingRaw.size()) : 0;
        if (room > 0) state.pendingRaw.append(chunk.data(), room);
    }

    if (needMore != 0) {
        state.validSlots = bits;
        return true;
    }

    std::string full = std::move(state.pendingRaw);
    state.pendingRaw.clear();
    state.validSlots = bits;

    const std::string trimmed = TrimSpaces(full);
    if (bits == 0 || trimmed.empty()) {
        state.active = false;
        state.title.clear();
        state.lines.clear();
        state.expireAt = 0.0;
        return true;
    }

    CompileShowMenuText(full, state);
    state.expireAt = (displayTime > 0) ? (nowSec + static_cast<double>(displayTime)) : 0.0;
    state.active = !state.lines.empty() || !state.title.empty();
    return true;
}

std::string EncodeMenuSelectCmd(int slot) {
    if (slot < 1 || slot > 10) return {};
    return "menuselect " + std::to_string(slot);
}

} // namespace in4
