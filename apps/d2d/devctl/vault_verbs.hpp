// SPDX-License-Identifier: GPL-3.0-or-later
// Vault spike verbs (lab only, d2d --vault-verbs; default off, not implied by --lab-verbs):
//   ground full [id]            one line per ground item: `#id raw=<hex> norm=<hex> <view>`
//   item full [id]              the same for carried items (read back what a create made)
//   item purge <id>             (spike housekeeping) delete a stored item
//   item create <hex> [stash|inv] [col row]   put a recorded item into the hero's stash or pack (first free spot
//                               without col row), reusing the save codec: the bytes are parsed by the save reader
//                               (d2s_items.hpp) and the item takes the id and the cell of a new unit.
//   ground take <id>            V1: `ground full <id>` then remove the unit from the floor (the bot keeps it in the DB)
//   item vault <id>             V1: `item full <id>` then remove the carried (grid or belt) item from the hero
//   item decode <hex>           READ-ONLY: parse recorded item bytes with the save reader and answer `decode <view>` with the
//                               identified flag forced to 1 (`was=<0|1>` keeps the recorded flag): prefix, suffix, rare names, the
//                               affix ids and the property list `stat:param:value;...` the bytes carry. Creates nothing, touches no
//                               unit, no hero state, no RNG (lab verb: d2d --vault-verbs; the bot fills the vault's held affixes with it).
//   item price <hex> [npc]      READ-ONLY: what a vendor PAYS for the recorded item bytes by the engine's own price function
//                               (d2d::rules::item_price, sell side, FUN_0062efb0: base, armor defence, quality extras, stat costs,
//                               sockets, ethereal and class quarters, the NPC's buy mult and max buy for the hero's difficulty). Answers
//                               `price npc=<id> sell=<as recorded> sell_id=<as if identified> was=<0|1>`; npc defaults to akara
//                               (a MonStats id of npc.txt, lower case; unknown: err npc). Creates nothing, touches no unit, hero or RNG state.
//   (V1) `item create` also takes `key=<token>`: a second create with the same token in this process answers `err dup`
//   (an item loaded from a save has uid 0 or its fingerprint, one made in play has the unit seed since upstream 0052ce7ff; a keyless
//   create of a record whose uid and code are already carried is refused `err dup same seed`, a keyed one is the caller's own identity).
// `raw` is the item as the save writer (d2s_write.hpp) writes it, as it lies; `norm` is the same item with its
// place cleared (stored, stash, 0,0), so two copies of one item compare byte for byte whatever the cell. V1: dead hero refuses
// (`err state`); no chest-proximity rule (U, lab verb: the bot walks first); every create, take and vault logs a
// ledger line and bumps a counter (`vault stats`). The verbs run on the main loop's pump, so each one is atomic
// within a tick (no Command round trip is needed).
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
#include <atomic>
#include <functional>
#include <set>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <string>
#include <vector>

namespace d2d::client::vault {

// The ledger: how many records this process created, took off the floor and vaulted from the pack.
inline std::atomic<int> g_creates{0}, g_takes{0}, g_vaults{0};
inline std::set<std::string>& created_keys() { static std::set<std::string> keys; return keys; }
inline std::string stats() { return std::format("vault creates={} takes={} vaults={}\nok\n", g_creates.load(), g_takes.load(), g_vaults.load()); }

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

// The inventory colour pair of an item (Scene::inv_tint_colour), set by the verbs that have a scene; null: the fields are left out.
using TintFn = std::function<std::pair<int, int>(const d2d::d2s::Item&)>;

inline std::string line(const d2d::d2s::Item& item, int id, const d2d::d2s::ItemTables& tables, std::uint32_t version, const std::string& extra = {}, const TintFn& tint = {}) {
    std::string colour;
    if (tint) { const auto [t, c] = tint(item); colour = std::format(" inv_tint={} inv_colour={} inv_pic={}", t, c, item.picture); }
    return std::format("#{} raw={} norm={} {}{}{}\n", id, write_hex(item, tables, version), write_hex(normalized(item), tables, version), extra, view(item), colour);
}

inline std::string ground_full(const std::vector<d2d::game::Loot::GroundItem>& ground, const d2d::d2s::ItemTables& tables, int only, const TintFn& tint = {}) {
    std::string out;
    for (const auto& entry : ground) {
        if (entry.gold > 0 || (only >= 0 && entry.id != only)) continue;
        out += line(entry.item, entry.id, tables, 0x60, std::format("at={:.1f},{:.1f} ", entry.x, entry.y), tint);
    }
    return out + "ok\n";
}

// V1: peek (the same line as `ground full <id>`), then remove the unit from the floor. Gold is not an item record.
inline std::string ground_take(std::vector<d2d::game::Loot::GroundItem>& ground, const d2d::d2s::ItemTables& tables, int id, bool dead) {
    if (dead) return "err state hero is dead\n";
    const auto found = std::ranges::find_if(ground, [&](const auto& entry) { return entry.id == id; });
    if (found == ground.end()) return "err item no such ground item\n";
    if (found->gold > 0) return "err gold gold is not an item record\n";
    const std::string out = line(found->item, found->id, tables, 0x60, std::format("at={:.1f},{:.1f} ", found->x, found->y));
    ground.erase(found);
    ++g_takes;
    d2d::log::info("vault take: ground unit {} removed (takes={})", id, g_takes.load());
    return out + "ok\n";
}

// V1: a carried grid or belt item into the record (the same line as `item full <id>`), then out of the hero.
inline std::string item_vault(std::vector<d2d::d2s::Item>& items, const d2d::d2s::ItemTables& tables, int id, bool dead) {
    if (dead) return "err state hero is dead\n";
    const auto found = std::ranges::find_if(items, [&](const auto& item) { return item.id == id; });
    if (found == items.end()) return "err item no such item\n";
    if (found->location == d2d::d2s::item_location::kEquipped) return "err place worn: take it off first\n";
    if (found->location == d2d::d2s::item_location::kCursor) return "err cursor the item is in the hand\n";
    if (found->location == d2d::d2s::item_location::kSocketed) return "err place socketed into another item\n";
    const std::string out = line(*found, found->id, tables, 0x60);
    items.erase(found);
    ++g_vaults;
    d2d::log::info("vault item: unit {} removed from the hero (vaults={})", id, g_vaults.load());
    return out + "ok\n";
}

inline std::string item_full(const std::vector<d2d::d2s::Item>& items, const d2d::d2s::ItemTables& tables, int only, const TintFn& tint = {}) {
    std::string out;
    for (const auto& item : items)
        if (only < 0 || item.id == only) out += line(item, item.id, tables, 0x60, {}, tint);
    return out + "ok\n";
}

// SPIKE only (drill housekeeping): remove a stored (grid) item by unit id so a long drill reuses the stash.
inline std::string item_purge(std::vector<d2d::d2s::Item>& items, int id) {
    const auto found = std::ranges::find_if(items, [&](const auto& item) { return item.id == id && item.location == d2d::d2s::item_location::kStored; });
    if (found == items.end()) return "err item no such stored item\n";
    items.erase(found);
    return "purge ok\nok\n";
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

// `item decode <hex>`: read-only (see the header). Same parse and the same trailing-bytes and version checks as `item create`.
inline std::string item_decode(const d2d::d2s::ItemTables& tables, std::uint32_t version, const std::vector<std::string>& args) {
    if (args.size() != 3) return "err item decode <hex>\n";
    const std::string& hex = args[2];
    if (hex.size() < 8 || hex.size() % 2) return "err parse odd or short hex\n";
    std::vector<std::byte> bytes;
    if (!parse_hex(hex, bytes)) return "err parse not hex\n";
    d2d::d2s::Item item;
    try {
        d2d::d2s::detail::Bits bits{ bytes, 0, version };
        item = d2d::d2s::detail::item(bits, tables);
        if ((bits.pos + 7) / 8 != bytes.size()) return "err parse trailing bytes\n";
    } catch (const std::exception& error) {
        return std::string("err parse ") + error.what() + "\n";
    }
    if (item.version != 101) return std::format("err version {}\n", item.version);
    const int was = item.identified ? 1 : 0;
    item.identified = true;
    return std::format("decode was={} {}\nok\n", was, view(item));
}

// `item price <hex> [npc]`: read-only (see the header). The same parse and checks as `item decode`.
template <class RulesT, class HeaderT>
inline std::string item_price(const RulesT& rules, const d2d::d2s::ItemTables& tables, std::uint32_t version, const HeaderT& header, const std::vector<std::string>& args) {
    if (args.size() < 3 || args.size() > 4) return "err item price <hex> [npc]\n";
    const std::string& hex = args[2];
    const std::string npc = args.size() == 4 ? args[3] : "akara";
    if (hex.size() < 8 || hex.size() % 2) return "err parse odd or short hex\n";
    std::vector<std::byte> bytes;
    if (!parse_hex(hex, bytes)) return "err parse not hex\n";
    if (!rules.npc_prices.contains(npc)) return "err npc " + npc + " is not in npc.txt (lower case ids: akara, gheed, ...)\n";
    d2d::d2s::Item item;
    try {
        d2d::d2s::detail::Bits bits{ bytes, 0, version };
        item = d2d::d2s::detail::item(bits, tables);
        if ((bits.pos + 7) / 8 != bytes.size()) return "err parse trailing bytes\n";
    } catch (const std::exception& error) {
        return std::string("err parse ") + error.what() + "\n";
    }
    if (item.version != 101) return std::format("err version {}\n", item.version);
    const int was = item.identified ? 1 : 0;
    const int as_recorded = d2d::rules::item_price(rules, item, npc, true, header);
    item.identified = true;
    const int as_identified = d2d::rules::item_price(rules, item, npc, true, header);
    return std::format("price npc={} sell={} sell_id={} was={}\nok\n", npc, as_recorded, as_identified, was);
}

template <class SceneT, class GameDataT, class CharacterT>
std::string item_create(const SceneT& scene, const GameDataT& game_data, CharacterT& hero, const std::vector<std::string>& all_args, bool dead) {
    if (dead) return "err state hero is dead\n";
    std::vector<std::string> args;
    std::string key;
    int identified = -1;   // identified=1|0: set the identified flag after the parse; absent: the record's own flag (unchanged default)
    for (const auto& arg : all_args) {
        if (arg.rfind("key=", 0) == 0) key = arg.substr(4);
        else if (arg == "identified=1" || arg == "identified=0") identified = arg.back() - '0';
        else if (arg.rfind("identified=", 0) == 0) return "err parse identified=0|1\n";
        else args.push_back(arg);
    }
    if (!key.empty() && created_keys().count(key)) return "err dup key already created in this game\n";
    if (args.size() < 3) return "err item create <hex> [stash|inv] [col row] [key=<token>] [identified=0|1]\n";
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
    if (identified >= 0) item.identified = identified != 0;
    // An item made in play carries a unit seed (its uid, upstream 0052ce7ff), which a real unit never shares: a keyless create of a record
    // whose seed and code are already carried would double that item. A create with a key=<token> names its own identity (a new token is a
    // deliberate new item, the same token twice is refused above), so the seed guard is for the keyless call only.
    if (key.empty() && std::ranges::any_of(hero.items, [&](const auto& have) { return have.uid == item.uid && have.code == item.code && item.uid != 0; })) return "err dup same seed and code already carried\n";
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
    if (!key.empty()) created_keys().insert(key);
    ++g_creates;
    d2d::log::info("vault create: {} as unit {} at {},{} (creates={})", hero.items.back().code, next_id, col, row, g_creates.load());
    return std::format("create id={} at={},{}\nok\n", next_id, col, row);
}

}  // namespace d2d::client::vault
