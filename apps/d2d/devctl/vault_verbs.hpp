// SPDX-License-Identifier: GPL-3.0-or-later
// Vault spike verbs (lab only, d2d --vault-verbs; default off, not implied by --lab-verbs):
//   ground full [id]            one line per ground item: `#id raw=<hex> norm=<hex> <view>`
//   item full [id]              the same for carried items (read back what a create made)
//   item purge <id>             (spike housekeeping) delete a stored item
//   item create <hex> [stash|inv] [col row]   put a recorded item into the hero's stash or pack (first free spot
//                               without col row), reusing the save codec: the bytes are parsed by the save reader
//                               (d2s_items.hpp) and the item takes the id and the cell of a new unit.
// `raw` is the item as the save writer (d2s_write.hpp) writes it, as it lies; `norm` is the same item with its
// place cleared (stored, stash, 0,0), so two copies of one item compare byte for byte whatever the cell. SPIKE: no
// chest-proximity rule, no ledger line; the V1 verb adds both.
#pragma once

#include <d2s_items.hpp>
#include <d2s_write.hpp>
#include <rules.hpp>
#include <loot.hpp>
#include <optional>
#include <tuple>
#include <gamedata.hpp>
#include <character.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <string>
#include <vector>

namespace d2d::client::vault {

inline std::uint32_t file_version(const d2d::d2s::Header& header) { return header.version ? header.version : 0x60; }

inline std::string to_hex(const std::vector<std::byte>& bytes) {
    std::string out;
    for (const auto byte : bytes) out += std::format("{:02x}", std::uint8_t(byte));
    return out;
}

inline std::string write_hex(const d2d::d2s::Item& item, const d2d::d2s::ItemTables& tables, std::uint32_t version) {
    d2d::d2s::detail::BitWriter writer;
    d2d::d2s::detail::write_item(writer, item, tables, version);
    writer.align();
    return to_hex(writer.out);
}

inline d2d::d2s::Item normalized(d2d::d2s::Item item) {
    item.location = d2d::d2s::item_location::kStored; item.panel = d2d::d2s::item_panel::kStash;
    item.column = 0; item.row = 0; item.slot = 0; item.id = -1;
    return item;
}

inline std::string view(const d2d::d2s::Item& item) {
    std::string out = std::format("code={} q={} ilvl={} uid={} id'd={} eth={} sock={} def={} dur={}/{} qty={} pre={} suf={} rare={},{} aff=", item.code, item.quality,
                                  item.ilvl, item.uid, item.identified ? 1 : 0, item.ethereal ? 1 : 0, item.sockets, item.defense, item.durability, item.max_durability,
                                  item.quantity, item.prefix, item.suffix, item.rare1, item.rare2);
    for (const int affix : item.affixes) out += std::format("{}.", affix);
    out += std::format(" set={} uniq={} rw={} nprops={} props=", item.set_id, item.unique_id, item.runeword_id, item.props.size());
    for (const auto& prop : item.props) out += std::format("{}:{}:{};", prop.stat, prop.param, prop.value);
    out += std::format(" children={}", item.socketed_items.size());
    return out;
}

inline std::string line(const d2d::d2s::Item& item, int id, const d2d::d2s::ItemTables& tables, std::uint32_t version) {
    return std::format("#{} raw={} norm={} {}\n", id, write_hex(item, tables, version), write_hex(normalized(item), tables, version), view(item));
}

inline std::string ground_full(const std::vector<d2d::game::Loot::GroundItem>& ground, const d2d::d2s::ItemTables& tables, int only) {
    std::string out;
    for (const auto& entry : ground) {
        if (entry.gold > 0 || (only >= 0 && entry.id != only)) continue;
        out += line(entry.item, entry.id, tables, 0x60);
    }
    return out + "ok\n";
}

inline std::string item_full(const std::vector<d2d::d2s::Item>& items, const d2d::d2s::ItemTables& tables, int only) {
    std::string out;
    for (const auto& item : items)
        if (only < 0 || item.id == only) out += line(item, item.id, tables, 0x60);
    return out + "ok\n";
}

// SPIKE only (drill housekeeping): remove a stored (grid) item by unit id so a long drill reuses the stash.
inline std::string item_purge(std::vector<d2d::d2s::Item>& items, int id) {
    const auto found = std::ranges::find_if(items, [&](const auto& item) { return item.id == id && item.location == d2d::d2s::item_location::kStored; });
    if (found == items.end()) return "err item no such stored item\n";
    items.erase(found);
    return "purge ok\nok\n";
}

template <class SceneT, class GameDataT, class CharacterT>
std::string item_create(const SceneT& scene, const GameDataT& game_data, CharacterT& hero, const std::vector<std::string>& args) {
    if (args.size() < 3) return "err item create <hex> [stash|inv] [col row]\n";
    const std::string& hex = args[2];
    if (hex.size() < 8 || hex.size() % 2) return "err parse odd or short hex\n";
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        const auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
        const int high = digit(hex[i]), low = digit(hex[i + 1]);
        if (high < 0 || low < 0) return "err parse not hex\n";
        bytes.push_back(std::byte(high * 16 + low));
    }
    const auto& tables = *game_data.item_tables;
    d2d::d2s::Item item;
    try {
        d2d::d2s::detail::Bits bits{ bytes, 0, file_version(hero.header) };
        item = d2d::d2s::detail::item(bits, tables);
        if ((bits.pos + 7) / 8 != bytes.size()) return "err parse trailing bytes\n";
    } catch (const std::exception& error) {
        return std::string("err parse ") + error.what() + "\n";
    }
    if (item.version != 101) return std::format("err version {}\n", item.version);
    if (std::ranges::any_of(hero.items, [&](const auto& have) { return have.uid == item.uid && have.code == item.code && item.uid != 0; })) return "err dup same seed and code already carried\n";
    const bool inv = args.size() >= 4 && args[3] == "inv";
    const int panel = inv ? d2d::d2s::item_panel::kInventory : d2d::d2s::item_panel::kStash;
    const auto& layout = inv ? game_data.inv_layout[std::size_t(std::max(hero.character_class, 0))] : game_data.stash_layout[hero.expansion ? 1 : 0];
    const int cols = layout.cols, rows = layout.rows;
    const auto [width, height] = d2d::rules::item_size(scene.rules, item.code);
    int col = args.size() >= 6 ? std::atoi(args[4].c_str()) : -1, row = args.size() >= 6 ? std::atoi(args[5].c_str()) : -1;
    if (col < 0) {
        std::vector<const d2d::d2s::Item*> placed;
        for (const auto& have : hero.items) if (have.location == d2d::d2s::item_location::kStored && have.panel == panel) placed.push_back(&have);
        std::tie(col, row) = d2d::rules::free_spot(scene.rules, placed, cols, rows, width, height, true);
        if (col < 0) return "err nospace no room there\n";
    }
    int next_id = 1;
    for (const auto& have : hero.items) next_id = std::max(next_id, have.id + 1);
    item.id = next_id;
    std::optional<d2d::d2s::Item> held = std::move(item);
    if (!d2d::rules::put_in_grid(scene.rules, hero.items, held, panel, cols, rows, col, row) || held) return "err place overlap or outside the grid\n";
    hero.items.back().id = next_id;
    return std::format("create id={} at={},{}\nok\n", next_id, col, row);
}

}  // namespace d2d::client::vault
