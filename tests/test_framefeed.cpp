// SPDX-License-Identifier: GPL-3.0-or-later
// test-links: screenshot
// The frame feed publishes drawn frames into the two-slot file, alternating slots, honours `every`, reads back the
// exact bytes, and stops when the lease runs out.
#include <framefeed.hpp>

#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

namespace fs = std::filesystem;

static std::uint64_t le(const std::vector<std::uint8_t>& b, std::size_t at, int n) {
    std::uint64_t v = 0;
    for (int i = n - 1; i >= 0; --i) v = (v << 8) | b[at + std::size_t(i)];
    return v;
}

static std::vector<std::uint8_t> slurp(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

int main() {
#if !defined(__unix__) && !defined(__APPLE__)
    return D2D_TEST_SKIPPED;
#else
    const fs::path path = fs::temp_directory_path() / ("d2d-framefeed-" + std::to_string(::getpid()) + ".ring");
    constexpr std::uint32_t kW = 8, kH = 4;
    std::vector<std::uint8_t> a(kW * kH * 4), b(kW * kH * 4, 0x55);
    for (std::size_t i = 0; i < a.size(); ++i) a[i] = std::uint8_t(i);

    d2d::screenshot::FrameFeed feed;
    assert(!feed.offer(a, kW, kH, 1, 40));                      // not started: nothing
    assert(!feed.start("relative.ring", 1, 1000).empty());
    assert(!feed.start(path, 0, 1000).empty());
    assert(!feed.start(path, 1, 50).empty());
    assert(feed.start(path, 2, 1000).empty());
    assert(!feed.offer(a, kW, kH, 1, 40));                      // every 2: the first is skipped
    assert(feed.offer(a, kW, kH, 2, 80));
    auto f = slurp(path);
    assert(f.size() == 64 + 2 * kW * 4 * kH);
    assert(std::memcmp(f.data(), "D2FF", 4) == 0 && le(f, 4, 4) == 1 && le(f, 8, 4) == kW && le(f, 12, 4) == kH);
    assert(le(f, 16, 4) == kW * 4 && le(f, 20, 4) == 1 && le(f, 24, 8) == 1 && le(f, 32, 8) == 2 && le(f, 40, 8) == 80);
    const std::size_t slot = kW * 4 * kH;
    assert(std::memcmp(f.data() + 64 + slot, a.data(), slot) == 0);   // seq 1 lives in slot 1
    assert(!feed.offer(b, kW, kH, 3, 120));
    assert(feed.offer(b, kW, kH, 4, 160));
    f = slurp(path);
    assert(le(f, 24, 8) == 2 && std::memcmp(f.data() + 64, b.data(), slot) == 0);
    assert(std::memcmp(f.data() + 64 + slot, a.data(), slot) == 0);  // the older frame is untouched

    // the lease ends: offers stop by themselves
    assert(feed.start(path, 1, 100).empty());
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    assert(!feed.offer(a, kW, kH, 5, 200));
    assert(!feed.active());
    // a restart begins a new sequence in the same file
    assert(feed.start(path, 1, 1000).empty());
    assert(feed.offer(a, kW, kH, 6, 240));
    f = slurp(path);
    assert(le(f, 24, 8) == 1);
    feed.stop();
    fs::remove(path);
    std::puts("framefeed ok");
    return 0;
#endif
}
