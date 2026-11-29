// SPDX-License-Identifier: GPL-3.0-or-later
// `cube make owned=<0|1> [clvl=N] [diff=N] <hex> [<hex> ...]` (devctl,
// read-only): what the Horadric Cube would make of the recorded items
// (save-codec bytes, as `item decode` takes them), by the game's own
// recipe table and the transmute's maker (rules::cube_dry), on copies and
// private seeds. Nothing is created, nothing leaves the hero, no seed moves.
//
// The Cube itself is not checked: d2d's transmute runs without a Cube in
// the pack (an engine leniency, left as it is), so the caller says whether
// the hero owns one. `owned=` is required; owned=0 answers `err nocube`.
// clvl and diff default to the hero's in a game; outside one both are
// required (the expansion flag and class are then expansion and -1).
//
// Answers (docs/control_channel.md):
//   cube row=<n> det=1 n=<outputs> consumed=<0,1,..>
//   #<k> raw=<hex> norm=<hex> code=.. q=.. ilvl=.. ...     one per output, k from 0
//   ok
// a random-roll row: `cube row=<n> det=0 why=random consumed=..` and no
// items; a portal row: `cube row=<n> det=0 why=portal ...`; no row:
// `err norecipe nothing happens`; bad bytes: `err parse ..` / `err version ..`.
#pragma once

#include <cube.hpp>
#include <d2s_items.hpp>
#include <d2s_write.hpp>
#include <rules.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace d2d::client::cube_verbs {

struct Hero { bool in_game = false; int clvl = 0, diff = 0, cls = -1; bool expansion = true; };

inline std::string to_hex(const std::vector<std::byte>& bytes) {
    std::string out;
    for (const auto byte : bytes) out += std::format("{:02x}", std::uint8_t(byte));
    return out;
}
inline std::string write_hex(const d2d::d2s::Item& item, const d2d::d2s::ItemTables& tables) {
    d2d::d2s::detail::BitWriter writer;
    d2d::d2s::detail::write_item(writer, item, tables);
    writer.align();
    return to_hex(writer.out);
}
inline bool parse_hex(const std::string& hex, std::vector<std::byte>& bytes) {
    const auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    for (std::size_t i = 0; i + 1 < hex.size(); i += 2) {
        const int high = digit(hex[i]), low = digit(hex[i + 1]);
        if (high < 0 || low < 0) return false;
        bytes.push_back(std::byte(high * 16 + low));
    }
    return true;
}
// The vault line's view fields (the same names `item full` prints on the lab line).
inline std::string view(const d2d::d2s::Item& item) {
    std::string out = std::format("code={} q={} ilvl={} uid={} id'd={} eth={} sock={} def={} dur={}/{} qty={} pre={} suf={} rare={},{} aff=", item.code,
                                  item.quality, item.ilvl, item.uid, item.identified ? 1 : 0, item.ethereal ? 1 : 0, item.sockets, item.defense,
                                  item.durability, item.max_durability, item.quantity, item.prefix, item.suffix, item.rare1, item.rare2);
    for (const int affix : item.affixes) out += std::format("{}.", affix);
    out += std::format(" set={} uniq={} rw={} nprops={} props=", item.set_id, item.unique_id, item.runeword_id, item.props.size());
    for (const auto& prop : item.props) out += std::format("{}:{}:{};", prop.stat, prop.param, prop.value);
    out += std::format(" children={}", item.socketed_items.size());
    return out;
}
inline d2d::d2s::Item normalized(d2d::d2s::Item item) {
    item.location = d2d::d2s::item_location::kStored; item.panel = d2d::d2s::item_panel::kStash;
    item.column = 0; item.row = 0; item.slot = 0; item.id = -1;
    return item;
}

inline std::string make(const d2d::rules::Tables& rules, const std::vector<d2d::rules::CubeRecipe>& recipes, const d2d::d2s::ItemTables& tables,
                        const Hero& hero, const std::vector<std::string>& args) {
    static const std::string usage = "err usage cube make owned=<0|1> [clvl=N] [diff=N] <hex> [<hex> ...]\n";
    if (args.size() < 3 || args[1] != "make") return usage;
    std::optional<bool> owned;
    std::optional<int> clvl, diff;
    std::vector<d2d::d2s::Item> items;
    for (std::size_t index = 2; index < args.size(); ++index) {
        const std::string& arg = args[index];
        const auto value = [&](std::string_view key) -> std::optional<int> {
            if (!arg.starts_with(key)) return std::nullopt;
            char* end = nullptr;
            const long number = std::strtol(arg.c_str() + key.size(), &end, 10);
            if (end == arg.c_str() + key.size() || *end) return std::nullopt;
            return int(number);
        };
        if (arg.starts_with("owned=")) {
            const auto v = value("owned=");
            if (!v || (*v != 0 && *v != 1)) return usage;
            owned = *v == 1;
            continue;
        }
        if (arg.starts_with("clvl=")) { clvl = value("clvl="); if (!clvl || *clvl < 1 || *clvl > 99) return usage; continue; }
        if (arg.starts_with("diff=")) { diff = value("diff="); if (!diff || *diff < 0 || *diff > 2) return usage; continue; }
        if (arg.size() < 8 || arg.size() % 2) return "err parse odd or short hex\n";
        std::vector<std::byte> bytes;
        if (!parse_hex(arg, bytes)) return "err parse not hex\n";
        try {
            d2d::d2s::detail::Bits bits{ bytes, 0 };
            auto item = d2d::d2s::detail::item(bits, tables);
            if ((bits.pos + 7) / 8 != bytes.size()) return "err parse trailing bytes\n";
            if (item.version != 101) return std::format("err version {}\n", item.version);
            item.location = d2d::d2s::item_location::kStored;
            item.panel = d2d::d2s::item_panel::kCube;
            items.push_back(std::move(item));
        } catch (const std::exception& error) {
            return std::string("err parse ") + error.what() + "\n";
        }
    }
    if (!owned) return usage;
    if (!*owned) return "err nocube the hero owns no Horadric Cube\n";
    if (items.empty()) return usage;
    if (items.size() > 12) return "err usage more items than the Cube holds\n";
    if (!hero.in_game && (!clvl || !diff)) return "err nogame not in a game: give clvl= and diff=\n";
    std::vector<const d2d::d2s::Item*> cube;
    for (const auto& item : items) cube.push_back(&item);
    const auto dry = d2d::rules::cube_dry(rules, recipes, cube, clvl.value_or(hero.clvl), diff.value_or(hero.diff), hero.expansion, hero.cls);
    if (dry.row < 0) return "err norecipe nothing happens\n";
    std::string consumed;
    for (const int index : dry.consumed) consumed += (consumed.empty() ? "" : ",") + std::to_string(index);
    if (!dry.deterministic)
        return std::format("cube row={} det=0 why={} consumed={}\nok\n", dry.row, dry.portal ? "portal" : "random", consumed);
    std::string out = std::format("cube row={} det=1 n={} consumed={}\n", dry.row, dry.items.size(), consumed);
    for (std::size_t index = 0; index < dry.items.size(); ++index) {
        auto item = dry.items[index];
        item.location = d2d::d2s::item_location::kStored;
        item.panel = d2d::d2s::item_panel::kCube;
        out += std::format("#{} raw={} norm={} {}\n", index, write_hex(item, tables), write_hex(normalized(item), tables), view(item));
    }
    return out + "ok\n";
}

}  // namespace d2d::client::cube_verbs
