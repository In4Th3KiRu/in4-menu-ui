#pragma once
#include <cstddef>
#include <cstdint>
#include <set>
#include <string_view>
#include <vector>

namespace in4 {

// Pure C++ BMP dynamic glyph tracker for Dear ImGui (16-bit ImWchar).
class DynamicGlyphTracker {
public:
    static constexpr size_t kMaxDynamicGlyphs = 8192;

    void SeedBaseRanges(const uint16_t* zeroTerminatedPairs);
    void SeedBaseUtf8(std::string_view utf8);

    // Decodes valid UTF-8 and queues unseen BMP codepoints into pending_.
    // Returns true if at least one new codepoint was queued.
    bool FeedUtf8(std::string_view utf8);

    bool HasPending() const noexcept { return !pending_.empty(); }
    size_t PendingCount() const noexcept { return pending_.size(); }
    size_t ExtraBakedCount() const noexcept { return extraBaked_.size(); }
    size_t RebuildCount() const noexcept { return rebuildCount_; }

    // Builds sorted, coalesced inclusive [lo, hi] pairs terminated by 0 covering
    // all extraBaked_ + pending_ codepoints.
    std::vector<uint16_t> BuildPendingAndExtraRanges() const;

    // Moves pending_ into baked_ + extraBaked_ and increments rebuildCount_.
    void CommitPending();

    // Clears extraBaked_ and pending_ (retains base baked_ state unless cleared too).
    void ResetDynamic();

private:
    static bool IsValidBmpGlyph(uint32_t cp) noexcept;
    static void DecodeUtf8Bmp(std::string_view utf8, std::vector<uint16_t>& out);

    std::set<uint16_t> baked_;
    std::set<uint16_t> extraBaked_;
    std::set<uint16_t> pending_;
    size_t rebuildCount_ = 0;
};

} // namespace in4
