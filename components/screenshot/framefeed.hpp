// SPDX-License-Identifier: GPL-3.0-or-later
// Frame feed: copy drawn frames into a two-slot shared file for a local viewer, so a live picture costs one memcpy on
// the game thread instead of a PNG encode per request. It only reads the framebuffer: it never draws a frame, never
// touches game state, and stops by itself when the viewer stops renewing its lease.
//
// File layout, little-endian:
//   0  "D2FF"   4 u32 version (1)   8 u32 width   12 u32 height   16 u32 stride (bytes per row)
//   20 u32 format (1 = RGBA8, r g b a)   24 u64 seq (frames published, stored last)   32 u64 frame   40 u64 game ms
//   48..63 reserved; slot 0 at 64, slot 1 at 64 + stride * height. Frame `seq` is in slot seq % 2.
// A reader takes seq, copies slot seq % 2, and keeps the copy if seq did not move meanwhile.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace d2d::screenshot {

class FrameFeed {
public:
    FrameFeed() = default;
    ~FrameFeed();
    FrameFeed(const FrameFeed&)            = delete;
    FrameFeed& operator=(const FrameFeed&) = delete;

    // Start or renew: publish every `every`-th offered frame to `path` until `lease_ms` of wall time pass without a
    // renewal. Returns an error text, empty on success. Renewing with another path switches files.
    std::string start(const std::filesystem::path& path, std::uint32_t every, std::uint32_t lease_ms);
    void stop();

    // Offer a drawn frame (RGBA8, width * height * 4 bytes); copies it when due. True when it was published.
    bool offer(std::span<const std::uint8_t> rgba, std::uint32_t width, std::uint32_t height,
               std::uint64_t frame, std::uint64_t game_ms);

    [[nodiscard]] bool active() const noexcept { return fd_ >= 0 || want_; }
    [[nodiscard]] std::uint64_t seq() const noexcept { return seq_; }

private:
    bool map(std::uint32_t width, std::uint32_t height);
    void unmap();

    std::filesystem::path path_;
    bool          want_ = false;
    int           fd_ = -1;
    std::uint8_t* base_ = nullptr;
    std::size_t   size_ = 0;
    std::uint32_t width_ = 0, height_ = 0;
    std::uint32_t every_ = 1, count_ = 0;
    std::uint64_t seq_ = 0;
    std::chrono::steady_clock::time_point deadline_{};
};

// The process-wide feed: the control verb starts it, the render loop offers frames.
FrameFeed& frame_feed();

}  // namespace d2d::screenshot
