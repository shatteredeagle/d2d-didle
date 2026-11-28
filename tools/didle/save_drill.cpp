// SPDX-License-Identifier: GPL-3.0-or-later
// didle lab drill (atomic save, 2026-11-28), not part of the build. A real
// failing write without root: RLIMIT_FSIZE below the save's size, SIGXFSZ
// ignored, so write(2) answers EFBIG on whatever filesystem <dir> is on.
//   (a) the pre-patch CharacterStore::replace pattern (ofstream, checked
//       before its close, rename) -> the live file is replaced by a short one;
//   (b) write_file_atomic -> error, live file and .bak byte-identical.
// Build: g++ -std=c++23 -Icomponents/d2s tools/didle/save_drill.cpp -o save_drill
// Run:   ./save_drill <dir>     exit 0 when (a) loses the file and (b) keeps it.
#include <save_file.hpp>

#include <csignal>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sys/resource.h>

namespace fs = std::filesystem;
static std::vector<std::uint8_t> read_all(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(in), {} };
}
static void put(const fs::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}
// The replace() of character_store.hpp before the patch, minus the .bak.
static std::string old_replace(const fs::path& file, const std::vector<std::uint8_t>& out) {
    fs::path tmp = file;
    tmp.replace_extension(".d2s.tmp");
    {
        std::ofstream file_out(tmp, std::ios::binary | std::ios::trunc);
        file_out.write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
        if (!file_out) return "couldn't write " + tmp.string();
    }
    std::error_code error;
    fs::rename(tmp, file, error);
    return error ? error.message() : std::string{};
}

int main(int argc, char** argv) {
    if (argc != 2) { std::fprintf(stderr, "usage: save_drill <dir>\n"); return 2; }
    const fs::path dir = argv[1];
    fs::create_directories(dir);
    std::vector<std::uint8_t> old_save(1400), new_save(1500);
    for (std::size_t i = 0; i < old_save.size(); ++i) old_save[i] = std::uint8_t(i * 3 + 1);
    for (std::size_t i = 0; i < new_save.size(); ++i) new_save[i] = std::uint8_t(i * 5 + 2);
    const auto a = dir / "OldWay.d2s", b = dir / "NewWay.d2s";
    put(a, old_save); put(b, old_save); put(dir / "NewWay.d2s.bak", old_save);
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit old{}; getrlimit(RLIMIT_FSIZE, &old);
    rlimit low = old; low.rlim_cur = 512;
    if (setrlimit(RLIMIT_FSIZE, &low) != 0) { std::perror("setrlimit"); return 2; }
    const auto why_a = old_replace(a, new_save);
    const auto why_b = d2d::d2s::write_file_atomic(b, new_save, true);
    setrlimit(RLIMIT_FSIZE, &old);
    const auto got_a = read_all(a), got_b = read_all(b), got_bak = read_all(dir / "NewWay.d2s.bak");
    std::printf("(a) pre-patch: answer \"%s\", live file %zu of %zu bytes, %s\n", why_a.c_str(), got_a.size(), old_save.size(),
                got_a == old_save ? "intact" : "LOST");
    std::printf("(b) patched:   answer \"%s\", live file %zu bytes %s, .bak %s, .tmp %s\n", why_b.c_str(), got_b.size(),
                got_b == old_save ? "intact" : "CHANGED", got_bak == old_save ? "intact" : "CHANGED",
                fs::exists(dir / "NewWay.d2s.tmp") ? "LEFT" : "gone");
    return got_a != old_save && got_b == old_save && got_bak == old_save && !why_b.empty() && !fs::exists(dir / "NewWay.d2s.tmp") ? 0 : 1;
}
