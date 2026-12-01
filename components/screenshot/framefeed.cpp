// SPDX-License-Identifier: GPL-3.0-or-later
#include "framefeed.hpp"

#include <atomic>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#include <bit>
#include <cstring>

#if defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#define D2D_FRAMEFEED 1
#endif

namespace d2d::screenshot {

namespace {

constexpr std::size_t   kHeader = 64;

#ifdef D2D_FRAMEFEED
constexpr std::uint32_t kVersion = 1, kRGBA8 = 1;
void put32(std::uint8_t* p, std::uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = std::uint8_t(v >> (8 * i)); }
#endif
void put64(std::uint8_t* p, std::uint64_t v) { for (int i = 0; i < 8; ++i) p[i] = std::uint8_t(v >> (8 * i)); }

}  // namespace

FrameFeed& frame_feed() {
    static FrameFeed feed;
    return feed;
}

FrameFeed::~FrameFeed() { unmap(); }

std::string FrameFeed::start(const std::filesystem::path& path, std::uint32_t every, std::uint32_t lease_ms) {
#ifndef D2D_FRAMEFEED
    (void)path; (void)every; (void)lease_ms;
    return "not supported on this platform";
#else
    if (!path.is_absolute()) return "path must be absolute";
    if (every < 1 || every > 250) return "every must be 1..250";
    if (lease_ms < 100 || lease_ms > 60000) return "lease must be 100..60000 ms";
    if (path != path_) {
        unmap();
        path_ = path;
    }
    want_  = true;
    every_ = every;
    deadline_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(lease_ms);
    return {};
#endif
}

void FrameFeed::stop() {
    want_ = false;
    unmap();
}

void FrameFeed::unmap() {
#ifdef D2D_FRAMEFEED
    if (base_) munmap(base_, size_);
    if (fd_ >= 0) ::close(fd_);
#endif
    base_ = nullptr;
    fd_ = -1;
    size_ = 0;
    width_ = height_ = 0;
    seq_ = 0;
}

bool FrameFeed::map(std::uint32_t width, std::uint32_t height) {
#ifndef D2D_FRAMEFEED
    (void)width; (void)height;
    return false;
#else
    unmap();
    const std::size_t size = kHeader + 2 * std::size_t(width) * 4 * height;
    const int fd = ::open(path_.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0) return false;
    if (::ftruncate(fd, off_t(size)) != 0) { ::close(fd); return false; }
    void* base = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (base == MAP_FAILED) { ::close(fd); return false; }
    fd_ = fd;
    base_ = static_cast<std::uint8_t*>(base);
    size_ = size;
    width_ = width;
    height_ = height;
    std::memcpy(base_, "D2FF", 4);
    put32(base_ + 4, kVersion);
    put32(base_ + 8, width);
    put32(base_ + 12, height);
    put32(base_ + 16, width * 4);
    put32(base_ + 20, kRGBA8);
    put64(base_ + 24, 0);   // a reader sees no frame until the first publish
    return true;
#endif
}

bool FrameFeed::offer(std::span<const std::uint8_t> rgba, std::uint32_t width, std::uint32_t height,
                      std::uint64_t frame, std::uint64_t game_ms) {
    if (!want_) return false;
    if (std::chrono::steady_clock::now() > deadline_) {   // the viewer went away
        stop();
        return false;
    }
    if (++count_ < every_) return false;
    count_ = 0;
    if (width == 0 || height == 0 || rgba.size() < std::size_t(width) * height * 4) return false;
    if ((width != width_ || height != height_ || !base_) && !map(width, height)) {
        stop();   // cannot write the file: give up until the next start
        return false;
    }
    const std::size_t slot = std::size_t(width) * 4 * height;
    const std::uint64_t next = seq_ + 1;
    std::memcpy(base_ + kHeader + (next % 2) * slot, rgba.data(), slot);
    put64(base_ + 32, frame);
    put64(base_ + 40, game_ms);
    if constexpr (std::endian::native == std::endian::little) {
#if defined(_MSC_VER)
        // MSVC has no __atomic builtins; the interlocked exchange is a full barrier (stronger than release).
        _InterlockedExchange64(reinterpret_cast<volatile __int64*>(base_ + 24), static_cast<__int64>(next));
#else
        __atomic_store_n(reinterpret_cast<std::uint64_t*>(base_ + 24), next, __ATOMIC_RELEASE);
#endif
    } else {
        std::atomic_thread_fence(std::memory_order_release);
        put64(base_ + 24, next);
    }
    seq_ = next;
    return true;
}

}  // namespace d2d::screenshot
