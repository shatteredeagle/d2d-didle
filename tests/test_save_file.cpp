// SPDX-License-Identifier: GPL-3.0-or-later
// test-links:
// test-includes: components/d2s
// didle lab patch (atomic save): write_file_atomic replaces the file whole or
// not at all. A failing write (the D2D_SAVE_FAIL_AFTER hook, and a real one:
// RLIMIT_FSIZE, so write(2) answers EFBIG on a real filesystem) leaves the
// live file byte-identical and no temp file; .bak keeps the replaced file.
#include <save_file.hpp>

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#include <unistd.h>
#else
#include <process.h>
#endif

namespace fs = std::filesystem;

// POSIX setenv/unsetenv/getpid do not exist on MSVC (same shim as test_userdir.cpp).
static void set_env(const char* name, const char* value) {
#ifdef _WIN32
    (void)::_putenv_s(name, value);   // empty value removes the variable
#else
    if (*value) (void)::setenv(name, value, 1);
    else (void)::unsetenv(name);
#endif
}
static int process_id() {
#ifdef _WIN32
    return ::_getpid();
#else
    return ::getpid();
#endif
}

static std::vector<std::uint8_t> read_all(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(in), {} };
}
static std::vector<std::uint8_t> bytes_of(std::size_t size, std::uint8_t seed) {
    std::vector<std::uint8_t> out(size);
    for (std::size_t i = 0; i < size; ++i) out[i] = std::uint8_t(seed + i * 7);
    return out;
}

int main() {
    const auto dir = fs::temp_directory_path() / ("d2d_save_file_" + std::to_string(process_id()));
    fs::remove_all(dir);
    fs::create_directories(dir);
    const auto file = dir / "Hero.d2s";
    const auto tmp = dir / "Hero.d2s.tmp", bak = dir / "Hero.d2s.bak";
    set_env("D2D_SAVE_FAIL_AFTER", "");

    // A first save: no .bak (nothing to keep), no temp file left.
    const auto first = bytes_of(1500, 1), second = bytes_of(1700, 2), third = bytes_of(1600, 3);
    assert(d2d::d2s::write_file_atomic(file, first, true).empty());
    assert(read_all(file) == first && !fs::exists(tmp) && !fs::exists(bak));

    // A second save keeps the first as .bak; a third moves .bak on.
    d2d::d2s::SaveFileNotes notes;
    assert(d2d::d2s::write_file_atomic(file, second, true, &notes).empty());
    assert(notes.bak.empty() && read_all(file) == second && read_all(bak) == first);
    assert(d2d::d2s::write_file_atomic(file, third, true).empty());
    assert(read_all(file) == third && read_all(bak) == second);
    // keep_bak false: .bak untouched.
    assert(d2d::d2s::write_file_atomic(file, first, false).empty());
    assert(read_all(file) == first && read_all(bak) == second);

    // The hook: ENOSPC after 100 bytes and at the first byte. Old file and
    // .bak as they were, no temp file, the reason names the file and errno.
    for (const char* limit : { "100", "0" }) {
        set_env("D2D_SAVE_FAIL_AFTER", limit);
        const auto why = d2d::d2s::write_file_atomic(file, third, true);
        assert(why.find("Hero.d2s.tmp") != std::string::npos && why.find("errno 28") != std::string::npos);
        assert(read_all(file) == first && read_all(bak) == second && !fs::exists(tmp));
    }
    set_env("D2D_SAVE_FAIL_AFTER", "junk");   // not a number: off
    assert(d2d::d2s::write_file_atomic(file, third, false).empty() && read_all(file) == third);
    set_env("D2D_SAVE_FAIL_AFTER", "");

#ifndef _WIN32
    // A real failing write: the file size limit below the new save's size.
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit old{};
    getrlimit(RLIMIT_FSIZE, &old);
    rlimit low = old;
    low.rlim_cur = 1024;
    if (setrlimit(RLIMIT_FSIZE, &low) == 0) {
        const auto big = bytes_of(4096, 9);
        const auto why = d2d::d2s::write_file_atomic(file, big, true);
        setrlimit(RLIMIT_FSIZE, &old);
        assert(!why.empty() && why.find("errno 27") != std::string::npos);   // EFBIG
        assert(read_all(file) == third && !fs::exists(tmp));
    }
#endif
    std::printf("save_file: ok\n");
    fs::remove_all(dir);
    return 0;
}
