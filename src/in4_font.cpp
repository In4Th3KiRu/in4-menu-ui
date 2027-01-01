#include "in4_font.h"

namespace in4 {

bool DynamicGlyphTracker::IsValidBmpGlyph(uint32_t cp) noexcept {
    if (cp < 0x0020u || cp > 0xFFFDu) return false;
    if (cp >= 0x007Fu && cp <= 0x009Fu) return false;
    if (cp >= 0xD800u && cp <= 0xDFFFu) return false;
    return true;
}

void DynamicGlyphTracker::DecodeUtf8Bmp(std::string_view utf8, std::vector<uint16_t>& out) {
    size_t i = 0;
    const size_t n = utf8.size();
    while (i < n) {
        const auto b0 = static_cast<unsigned char>(utf8[i]);
        uint32_t cp = 0;
        size_t len = 0;

        if (b0 < 0x80u) {
            cp = b0;
            len = 1;
        } else if ((b0 & 0xE0u) == 0xC0u) {
            if (i + 1 >= n) break;
            const auto b1 = static_cast<unsigned char>(utf8[i + 1]);
            if ((b1 & 0xC0u) != 0x80u) { ++i; continue; }
            cp = ((b0 & 0x1Fu) << 6) | (b1 & 0x3Fu);
            if (cp < 0x80u) { i += 2; continue; } // overlong
            len = 2;
        } else if ((b0 & 0xF0u) == 0xE0u) {
            if (i + 2 >= n) break;
            const auto b1 = static_cast<unsigned char>(utf8[i + 1]);
            const auto b2 = static_cast<unsigned char>(utf8[i + 2]);
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) { ++i; continue; }
            cp = ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
            if (cp < 0x800u) { i += 3; continue; } // overlong
            len = 3;
        } else if ((b0 & 0xF8u) == 0xF0u) {
            // Valid 4-byte UTF-8 decodes to >= U+10000 (supplementary plane, outside 16-bit ImWchar).
            if (i + 3 >= n) break;
            const auto b1 = static_cast<unsigned char>(utf8[i + 1]);
            const auto b2 = static_cast<unsigned char>(utf8[i + 2]);
            const auto b3 = static_cast<unsigned char>(utf8[i + 3]);
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) {
                ++i;
                continue;
            }
            i += 4;
            continue;
        } else {
            ++i;
            continue;
        }

        i += len;
        if (IsValidBmpGlyph(cp)) {
            out.push_back(static_cast<uint16_t>(cp));
        }
    }
}

void DynamicGlyphTracker::SeedBaseRanges(const uint16_t* zeroTerminatedPairs) {
    if (!zeroTerminatedPairs) return;
    for (size_t i = 0; zeroTerminatedPairs[i] != 0; i += 2) {
        const uint16_t lo = zeroTerminatedPairs[i];
        const uint16_t hi = zeroTerminatedPairs[i + 1];
        if (hi == 0 || lo > hi) break;
        for (uint32_t cp = lo; cp <= hi; ++cp) {
            if (IsValidBmpGlyph(cp)) {
                baked_.insert(static_cast<uint16_t>(cp));
            }
        }
    }
}

void DynamicGlyphTracker::SeedBaseUtf8(std::string_view utf8) {
    std::vector<uint16_t> cps;
    cps.reserve(utf8.size());
    DecodeUtf8Bmp(utf8, cps);
    for (uint16_t cp : cps) {
        baked_.insert(cp);
    }
}

bool DynamicGlyphTracker::FeedUtf8(std::string_view utf8) {
    std::vector<uint16_t> cps;
    cps.reserve(utf8.size());
    DecodeUtf8Bmp(utf8, cps);

    bool added = false;
    for (uint16_t cp : cps) {
        if (extraBaked_.size() + pending_.size() >= kMaxDynamicGlyphs) break;
        if (baked_.count(cp) != 0 || pending_.count(cp) != 0) continue;
        pending_.insert(cp);
        added = true;
    }
    return added;
}

std::vector<uint16_t> DynamicGlyphTracker::BuildPendingAndExtraRanges() const {
    std::set<uint16_t> combined = extraBaked_;
    combined.insert(pending_.begin(), pending_.end());

    std::vector<uint16_t> ranges;
    if (combined.empty()) {
        ranges.push_back(0);
        return ranges;
    }

    auto it = combined.begin();
    uint16_t runStart = *it;
    uint16_t runEnd   = *it;
    ++it;
    for (; it != combined.end(); ++it) {
        if (*it == static_cast<uint16_t>(runEnd + 1)) {
            runEnd = *it;
        } else {
            ranges.push_back(runStart);
            ranges.push_back(runEnd);
            runStart = *it;
            runEnd   = *it;
        }
    }
    ranges.push_back(runStart);
    ranges.push_back(runEnd);
    ranges.push_back(0);
    return ranges;
}

void DynamicGlyphTracker::CommitPending() {
    if (pending_.empty()) return;
    for (uint16_t cp : pending_) {
        baked_.insert(cp);
        extraBaked_.insert(cp);
    }
    pending_.clear();
    ++rebuildCount_;
}

void DynamicGlyphTracker::ResetDynamic() {
    for (uint16_t cp : extraBaked_) {
        baked_.erase(cp);
    }
    extraBaked_.clear();
    pending_.clear();
}

} // namespace in4
