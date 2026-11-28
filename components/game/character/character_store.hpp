// SPDX-License-Identifier: GPL-3.0-or-later
// The CharacterStore (docs/design/multiplayer.md, rule 7): where the game
// server loads characters from and writes them to, kept apart from the live
// game. Locally, the .d2s files in the save directory (d2s_write.hpp).
// A save is written only when the new bytes parse back as the same
// character; into a temp file renamed over the old one (save_file.hpp:
// checked writes, fsync, rename; a failed write leaves the old file); and
// the save it replaces is kept as .d2s.bak when that one is a whole save
// (magic, size field, checksum), so a bad file never replaces a good .bak
// (didle lab patch, atomic save 2026-11-28).
#pragma once

#include "gamedata.hpp"

#include <d2s.hpp>
#include <d2s_items.hpp>
#include <d2s_write.hpp>
#include <rules.hpp>
#include <save_file.hpp>
#include <log.hpp>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace d2d::game {

struct CharacterStore {
    std::filesystem::path dir;
    const d2d::d2s::ItemTables* tables = nullptr;

    [[nodiscard]] std::filesystem::path path(const std::string& name) const { return dir / (name + ".d2s"); }

    // Writes the character; "" when it's done, else why not (nothing written).
    // `merc`: what the merc wears (write_save's), nullptr to keep the file's.
    std::string save(const d2d::d2s::Header& header, const d2d::d2s::Stats& stats, const std::vector<d2d::d2s::Item>& items,
                     const std::vector<d2d::d2s::Item>* corpse = nullptr, const std::vector<d2d::d2s::Item>* merc = nullptr) const {
        namespace fs = std::filesystem;
        if (!tables) return "no item tables";
        if (header.name.empty() || header.name.find_first_of("/\\.") != std::string::npos) return "bad name";
        const auto file = path(header.name);
        std::vector<char> raw;
        if (std::ifstream file_in(file, std::ios::binary); file_in) raw.assign(std::istreambuf_iterator<char>(file_in), {});
        std::vector<std::byte> out;
        try {
            out = d2d::d2s::write_save(std::as_bytes(std::span(raw)), header, stats, items, *tables, corpse, merc);
            const auto back = d2d::d2s::parse_header(out);
            const auto bst = d2d::d2s::parse_stats(out, *tables);
            const auto bitems = d2d::d2s::parse_items(out, *tables);
            if (back.name != header.name || bst.get(d2d::d2s::kLevel) != stats.get(d2d::d2s::kLevel) || bitems.size() != items.size())
                return "the written save didn't read back";        } catch (const std::exception& error) {
            return std::string("write failed: ") + error.what();
        }
        return replace(file, raw, out);
    }

    // A whole .d2s from elsewhere (a game.exe host's save-back, net-join.md
    // "Save-back"): written when it parses as a save of `name` with a
    // good checksum. FUN_0045c520 checks only the magic and the size; d2d
    // checks more and keeps the .bak, as save() does.
    std::string save_bytes(const std::string& name, std::span<const std::byte> bytes) const {
        if (!tables) return "no item tables";
        if (name.empty() || name.find_first_of("/\\.") != std::string::npos) return "bad name";
        try {
            if (d2d::d2s::parse_header(bytes).name != name) return "the save is another character's";
            std::uint32_t checksum = 0;
            std::memcpy(&checksum, bytes.data() + 0x0c, 4);
            if (checksum != d2d::d2s::save_checksum(bytes)) return "bad checksum";
            d2d::d2s::parse_items(bytes, *tables);
        } catch (const std::exception& error) {
            return std::string("not a save: ") + error.what();
        }
        const auto file = path(name);
        std::vector<char> raw;
        if (std::ifstream file_in(file, std::ios::binary); file_in) raw.assign(std::istreambuf_iterator<char>(file_in), {});
        return replace(file, raw, { bytes.begin(), bytes.end() });
    }

public:
    // A whole save: the magic, the size field (+0x08) equal to the length,
    // and the checksum (+0x0C). What may become the .d2s.bak.
    [[nodiscard]] static bool whole_save(std::span<const std::byte> bytes) {
        if (bytes.size() < 0x10) return false;
        std::uint32_t magic = 0, size = 0, checksum = 0;
        std::memcpy(&magic, bytes.data(), 4);
        std::memcpy(&size, bytes.data() + 0x08, 4);
        std::memcpy(&checksum, bytes.data() + 0x0c, 4);
        return magic == 0xaa55aa55u && size == bytes.size() && checksum == d2d::d2s::save_checksum(bytes);
    }

private:
    // `out` over `file` (whose bytes were `raw`): `raw` kept as the .bak
    // when it is a whole save, then the atomic write. A failure is logged
    // at error level here and returned; `file` is then as it was.
    std::string replace(const std::filesystem::path& file, const std::vector<char>& raw, const std::vector<std::byte>& out) const {
        std::error_code error;
        std::filesystem::create_directories(dir, error);
        d2d::d2s::SaveFileNotes notes;
        // A whole save always becomes the .bak; one that isn't only when
        // there is no .bak yet (the first save over a file d2d didn't make,
        // as before), so it never replaces a .bak.
        const bool whole = whole_save(std::as_bytes(std::span(raw)));
        const bool keep = !raw.empty() && (whole || !std::filesystem::exists(file.string() + ".bak", error));
        auto why = d2d::d2s::write_file_atomic(file, out, keep, &notes);
        if (!why.empty()) {
            d2d::log::error("SAVE FAILED, kept the previous {}: {}", file.string(), why);
            return "couldn't save " + file.string() + ": " + why;
        }
        if (!raw.empty() && !whole) d2d::log::warn("{}: the replaced save was not whole ({} bytes){}", file.string(), raw.size(), keep ? ", kept as the first .bak" : "; .bak left as it was");
        if (!notes.bak.empty()) d2d::log::error("save {}: {}", file.string(), notes.bak);
        if (!notes.dir_sync.empty()) d2d::log::warn("save {}: {}", file.string(), notes.dir_sync);
        return {};
    }
};

// A character made in d2d (the char-create screen): CharStats.txt's start
// (stats, life = vit + hpadd, mana = int, stamina; the start skill at 1;
// its items: rarm / larm in the hands, potions in the belt, the rest in
// the inventory), level 1, normal difficulty, no hotkeys. A stack comes
// full (javelins: 60), a quiver with 250 in a hand or 100 elsewhere.
// Each item of the first slot gets +1 to StartSkill (FUN_00534c70: stat
// 0x6b, item_singleskill, param the skill: Fire Bolt on the Sorceress's
// staff, Raise Skeleton on the Necromancer's wand).
struct NewCharacter { d2d::d2s::Header header; d2d::d2s::Stats stats; std::vector<d2d::d2s::Item> items; };
NewCharacter new_character(const GameData& game_data, int cls, const std::string& name, bool hardcore, bool expansion, d2d::rules::Rng& rng);

}  // namespace d2d::game
