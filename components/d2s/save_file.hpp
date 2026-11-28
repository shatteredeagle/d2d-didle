// SPDX-License-Identifier: GPL-3.0-or-later
// didle lab patch (atomic save, 2026-11-28): how a save file reaches the disk.
// The bytes go to <file>.tmp in the same folder; every write, the fsync and
// the close are checked; only then is the live file replaced by rename(2) and
// the folder synced. On any error the temp file is removed and the live file
// is left exactly as it was. Before the rename the live file can be kept as
// <file>.bak (a hard link, so it costs no space on a full disk; a copy where
// links don't work).
//
// Before this, CharacterStore checked the ofstream before its close: a save
// small enough to sit in the stream buffer was flushed only at the close, so
// ENOSPC there went unseen and an empty temp file was renamed over the live
// .d2s (a 0 byte hero, 2026-11-28).
//
// Fault injection for lab drills, default off: D2D_SAVE_FAIL_AFTER=<n> makes
// every save-file write fail with ENOSPC once <n> bytes of that file are
// written (0: the first write fails). Unset or not a number: no effect.
#pragma once

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <span>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <cstdio>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace d2d::d2s {

namespace detail {
inline long long save_fail_after() {
    const char* text = std::getenv("D2D_SAVE_FAIL_AFTER");
    if (!text || !*text) return -1;
    char* end = nullptr;
    const long long value = std::strtoll(text, &end, 10);
    return end && *end == '\0' && value >= 0 ? value : -1;
}
inline std::string errno_text(const std::string& what, const std::filesystem::path& path, int code) {
    return what + " " + path.string() + ": " + std::strerror(code) + " (errno " + std::to_string(code) + ")";
}
}   // namespace detail

// What write_file_atomic did besides the main write: why the .bak or the
// folder sync didn't happen (the save itself still counts).
struct SaveFileNotes { std::string bak, dir_sync; };

// `bytes` as `file`. "" when done; else why not, and `file` is untouched.
// `keep_bak`: the live file (when there is one) becomes <file>.bak first.
inline std::string write_file_atomic(const std::filesystem::path& file, std::span<const std::byte> bytes, bool keep_bak = false,
                                     SaveFileNotes* notes = nullptr) {
    namespace fs = std::filesystem;
    const fs::path tmp = file.string() + ".tmp";
    const long long fail_after = detail::save_fail_after();
#ifdef _WIN32
    std::FILE* out = std::fopen(tmp.string().c_str(), "wb");
    if (!out) return detail::errno_text("open", tmp, errno);
    std::size_t done = 0;
    int code = 0;
    while (done < bytes.size()) {
        std::size_t chunk = bytes.size() - done;
        if (fail_after >= 0) {
            if (done >= std::size_t(fail_after)) { code = ENOSPC; break; }
            chunk = std::min(chunk, std::size_t(fail_after) - done);
        }
        const auto wrote = std::fwrite(bytes.data() + done, 1, chunk, out);
        done += wrote;
        if (wrote != chunk) { code = errno ? errno : EIO; break; }
    }
    if (!code && std::fflush(out) != 0) code = errno ? errno : EIO;
    if (std::fclose(out) != 0 && !code) code = errno ? errno : EIO;
    if (code) { std::error_code ignore; fs::remove(tmp, ignore); return detail::errno_text("write", tmp, code); }
#else
    const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return detail::errno_text("open", tmp, errno);
    const auto fail = [&](const char* what, int code) {
        ::close(fd);
        ::unlink(tmp.c_str());
        return detail::errno_text(what, tmp, code);
    };
    std::size_t done = 0;
    while (done < bytes.size()) {
        std::size_t chunk = bytes.size() - done;
        if (fail_after >= 0) {
            if (done >= std::size_t(fail_after)) return fail("write", ENOSPC);
            chunk = std::min(chunk, std::size_t(fail_after) - done);
        }
        const auto wrote = ::write(fd, bytes.data() + done, chunk);
        if (wrote < 0) {
            if (errno == EINTR) continue;
            return fail("write", errno);
        }
        if (wrote == 0) return fail("write", EIO);
        done += std::size_t(wrote);
    }
    if (::fsync(fd) != 0) return fail("fsync", errno);
    if (::close(fd) != 0) {
        const int code = errno;
        ::unlink(tmp.c_str());
        return detail::errno_text("close", tmp, code);
    }
#endif
    std::error_code error;
    if (keep_bak && fs::exists(file, error)) {
        const fs::path bak = file.string() + ".bak", bak_tmp = file.string() + ".bak.tmp";
        fs::remove(bak_tmp, error);
        fs::create_hard_link(file, bak_tmp, error);
        if (error) {   // no links here: a copy (needs room, may fail on a full disk)
            fs::remove(bak_tmp, error);
            fs::copy_file(file, bak_tmp, fs::copy_options::overwrite_existing, error);
        }
        if (!error) fs::rename(bak_tmp, bak, error);
        if (error) {
            fs::remove(bak_tmp, error);
            if (notes) notes->bak = "kept no " + bak.string() + ": " + error.message();
        }
    }
    fs::rename(tmp, file, error);
    if (error) {
        std::error_code ignore;
        fs::remove(tmp, ignore);
        return "rename " + tmp.string() + " -> " + file.string() + ": " + error.message() + " (errno " + std::to_string(error.value()) + ")";
    }
#ifndef _WIN32
    const auto folder = file.has_parent_path() ? file.parent_path() : fs::path(".");
    if (const int dir = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC); dir >= 0) {
        if (::fsync(dir) != 0 && errno != EINVAL && notes) notes->dir_sync = detail::errno_text("fsync", folder, errno);
        ::close(dir);
    } else if (notes) {
        notes->dir_sync = detail::errno_text("open", folder, errno);
    }
#endif
    return {};
}

inline std::string write_file_atomic(const std::filesystem::path& file, const std::vector<std::uint8_t>& bytes, bool keep_bak = false,
                                     SaveFileNotes* notes = nullptr) {
    return write_file_atomic(file, std::as_bytes(std::span(bytes)), keep_bak, notes);
}

}   // namespace d2d::d2s
