// SPDX-License-Identifier: GPL-3.0-or-later
// Direct equip verbs (private lab fork, d2d --item-verbs / --lab-verbs / --vault-verbs; refused in a measured run):
//   item equipdirect <hex> <slot> [identified=0|1]   a unit made from the item hex straight into a body slot in ONE call
//   item unequipdirect <slot> | charm <id>           the worn unit out of the character, answered as hex
//   item wearset <slot>=<hex> ... (up to 12)         equipdirect for each piece in a safe order, one result line each
// The wear check is the game's own (rules::can_wear, then rules::equip for the swap and the hands), run on a copy of
// the items; only a success replaces them. Units that come off are deleted and returned serialised. No cursor, no
// pack hop, no click, no town or chest rule. Spec: the ops repo docs/private/devp29-directequip.md.
#pragma once

#include "vault_verbs.hpp"

#include <inventory.hpp>
#include <item_text.hpp>

#include <cctype>
#include <climits>
#include <set>

namespace d2d::client::vault::direct {

namespace body = d2d::d2s::body_location;

inline constexpr int kCharm = 100;   // pseudo slot: a charm acts from the pack

inline int slot_of(const std::string& name) {
    static const std::pair<const char*, int> names[] = { { "head", 1 }, { "neck", 2 }, { "torso", 3 }, { "rarm", 4 }, { "rhand", 4 }, { "larm", 5 }, { "lhand", 5 },
                                                          { "rring", 6 }, { "lring", 7 }, { "belt", 8 }, { "feet", 9 }, { "gloves", 10 }, { "charm", kCharm } };
    for (const auto& [text, slot] : names) if (name == text) return slot;
    if (!name.empty() && name.size() <= 2 && std::ranges::all_of(name, [](unsigned char c) { return std::isdigit(c); })) {
        const int slot = std::atoi(name.c_str());
        if (slot >= body::kFirst && slot <= body::kLast) return slot;
    }
    return -1;
}

struct Result {
    bool ok = false;
    std::string err, text;            // err: `<reason> <text>`
    int slot = 0, id = 0, col = -1, row = -1;
    std::vector<std::string> raw, norm;
};

inline std::string join(const std::vector<std::string>& parts) {
    std::string out;
    for (const auto& part : parts) out += (out.empty() ? "" : ",") + part;
    return out;
}

inline Result fail(std::string reason, std::string text = {}) { Result r; r.err = std::move(reason) + (text.empty() ? "" : " " + text); return r; }

inline bool dead(const auto& world) { return world.fight.dead(); }

// Serialise a unit that leaves the character.
inline void keep(Result& result, const d2d::d2s::Item& item, const d2d::d2s::ItemTables& tables, std::uint32_t version) {
    result.raw.push_back(write_hex(item, tables, version));
    result.norm.push_back(write_hex(normalized(item), tables, version));
}

template <class WorldT, class GameDataT>
Result equip(WorldT& world, const GameDataT& game_data, const std::string& hex, int slot, int identified) {
    if (!world.actor) return fail("state", "not in a game");
    if (dead(world)) return fail("state", "hero is dead");
    auto& character = world.actor->character;
    const int cls = character.header.cls;
    const auto& tables = game_data.rules;
    const auto& item_tables = *game_data.item_tables;
    const auto version = file_version(character.header);
    if (hex.size() < 8 || hex.size() % 2) return fail("parse", "odd or short hex");
    std::vector<std::byte> bytes;
    if (!parse_hex(hex, bytes)) return fail("parse", "not hex");
    d2d::d2s::Item item;
    try {
        d2d::d2s::detail::Bits bits{ bytes, 0, version };
        item = d2d::d2s::detail::item(bits, item_tables);
        if ((bits.pos + 7) / 8 != bytes.size()) return fail("parse", "trailing bytes");
    } catch (const std::exception& error) {
        return fail("parse", error.what());
    }
    if (item.version != 101) return fail("version", std::to_string(item.version));
    if (identified >= 0) item.identified = identified != 0;
    if (item.uid != 0 && std::ranges::any_of(character.items, [&](const auto& have) { return have.uid == item.uid && have.code == item.code; }))
        return fail("dup", "same seed and code already carried");
    int next_id = 1;
    for (const auto& have : character.items) next_id = std::max(next_id, have.id + 1);
    item.id = next_id;
    const auto* info = d2d::rules::info_of(tables, item);
    if (!info) return fail("item", "unknown item code " + item.code);
    const auto type = tables.types.find(info->type);

    if (slot == kCharm) {   // pack item: the first free cell
        if (type == tables.types.end() || !d2d::rules::type_is(tables, info->type, "char")) return fail("slot", "not a charm");
        const auto& layout = game_data.inv_layout[std::size_t(std::max(cls, 0))];
        std::vector<const d2d::d2s::Item*> placed;
        for (const auto& have : character.items) if (have.location == d2d::d2s::item_location::kStored && have.panel == d2d::d2s::item_panel::kInventory) placed.push_back(&have);
        const auto [width, height] = d2d::rules::item_size(tables, item.code);
        const auto [col, row] = d2d::rules::free_spot(tables, placed, layout.cols, layout.rows, width, height, true);
        if (col < 0) return fail("nospace", "no room in the pack");
        std::optional<d2d::d2s::Item> held = item;
        if (!d2d::rules::put_in_grid(tables, character.items, held, d2d::d2s::item_panel::kInventory, layout.cols, layout.rows, col, row) || held) return fail("nospace", "place failed");
        character.items.back().id = next_id;
        Result ok; ok.ok = true; ok.slot = kCharm; ok.id = next_id; ok.col = col; ok.row = row;
        return ok;
    }

    if (slot < body::kFirst || slot > body::kLast) return fail("slot", "unknown slot");
    if (type == tables.types.end() || (type->second.body[0] != slot && type->second.body[1] != slot)) return fail("slot", "the item does not fit that slot");
    if (const auto class_code = d2d::rules::type_class(tables, info->type); !class_code.empty() && (cls < 0 || cls > 6 || class_code != d2d::rules::kClassCode[std::size_t(cls)]))
        return fail("class", "another class's item");
    if (!item.identified) return fail("identified", "an unidentified unit cannot be worn");
    const auto wear = d2d::game::wearer(game_data, cls, character.items, character.stats);
    const int needed = d2d::game::required_level(game_data, item, cls);
    if (!d2d::rules::can_wear(tables, item, slot, wear, needed)) {
        if (!d2d::rules::meets_stats(*info, item, INT_MAX, INT_MAX, wear.lvl, needed, &tables)) return fail("level", "character level too low");
        if (!d2d::rules::meets_stats(*info, item, wear.str, INT_MAX, INT_MAX, needed, &tables)) return fail("str", "strength too low");
        if (!d2d::rules::meets_stats(*info, item, INT_MAX, wear.dex, INT_MAX, needed, &tables)) return fail("dex", "dexterity too low");
        return fail("requirements", "cannot wear it");
    }
    // The game's own swap on a copy, with a roomy virtual pack so the other hand's unit has somewhere to go; those units are then
    // deleted from the copy and returned.
    auto work = character.items;
    std::set<int> worn_before;
    for (const auto& have : work) if (have.location == d2d::d2s::item_location::kEquipped) worn_before.insert(have.id);
    std::optional<d2d::d2s::Item> held = item;
    int kept_weapon = world.actor->kept_weapon;
    const auto& layout = game_data.inv_layout[std::size_t(std::max(cls, 0))];
    if (!d2d::rules::equip(tables, work, held, slot, wear, needed, layout.cols, 64, &kept_weapon)) return fail("hands", "the hands cannot be arranged");
    if (!std::ranges::any_of(work, [&](const auto& have) { return have.id == next_id && have.location == d2d::d2s::item_location::kEquipped; })) return fail("hands", "the unit was joined to a stack");
    Result result;
    if (held) { keep(result, *held, item_tables, version); }
    for (auto& have : work)
        if (worn_before.count(have.id) && have.location == d2d::d2s::item_location::kStored) { keep(result, have, item_tables, version); have.id = -1; }
    std::erase_if(work, [](const auto& have) { return have.id == -1; });
    character.items = std::move(work);
    world.actor->kept_weapon = kept_weapon;
    if (slot == body::kBelt) world.spill_belt(world.now);
    d2d::game::settle_requirements(game_data, character);
    world.hand_skills(world.now);
    result.ok = true; result.slot = slot; result.id = next_id;
    d2d::log::info("direct equip: {} as unit {} in slot {} ({} removed)", item.code, next_id, slot, result.raw.size());
    return result;
}

template <class WorldT, class GameDataT>
Result unequip(WorldT& world, const GameDataT& game_data, int slot, int charm_id) {
    if (!world.actor) return fail("state", "not in a game");
    if (dead(world)) return fail("state", "hero is dead");
    auto& character = world.actor->character;
    const auto& tables = game_data.rules;
    const auto version = file_version(character.header);
    auto found = character.items.end();
    if (slot == kCharm) {
        found = std::ranges::find_if(character.items, [&](const auto& have) { return have.id == charm_id && have.location == d2d::d2s::item_location::kStored && have.panel == d2d::d2s::item_panel::kInventory; });
        const auto* info = found != character.items.end() ? d2d::rules::info_of(tables, *found) : nullptr;
        if (!info || !d2d::rules::type_is(tables, info->type, "char")) return fail("empty", "no such charm in the pack");
    } else {
        if (slot < body::kFirst || slot > body::kLast) return fail("slot", "unknown slot");
        found = std::ranges::find_if(character.items, [&](const auto& have) { return have.location == d2d::d2s::item_location::kEquipped && have.slot == slot; });
        if (found == character.items.end()) return fail("empty", "nothing worn there");
        d2d::rules::wield_leaves(tables, character.items, *found);
    }
    Result result;
    result.id = found->id;
    keep(result, *found, *game_data.item_tables, version);
    character.items.erase(found);
    if (slot == body::kBelt) world.spill_belt(world.now);
    d2d::game::settle_requirements(game_data, character);
    world.hand_skills(world.now);
    result.ok = true; result.slot = slot;
    d2d::log::info("direct unequip: unit {} from slot {}", result.id, slot);
    return result;
}

template <class WorldT, class GameDataT>
std::string equip_reply(WorldT& world, const GameDataT& game_data, const std::vector<std::string>& all_args) {
    std::vector<std::string> args;
    int identified = -1;
    for (const auto& arg : all_args) {
        if (arg == "identified=1" || arg == "identified=0") identified = arg.back() - '0';
        else args.push_back(arg);
    }
    if (args.size() != 4) return "err parse item equipdirect <hex> <slot> [identified=0|1]\n";
    const int slot = slot_of(args[3]);
    if (slot < 0) return "err slot unknown slot " + args[3] + "\n";
    const auto r = equip(world, game_data, args[2], slot, identified);
    if (!r.ok) return "err " + r.err + "\n";
    if (slot == kCharm) return std::format("ok equipped charm id={} removed= at={},{}\n", r.id, r.col, r.row);
    return std::format("ok equipped {} id={} removed={} removed_norm={}\n", r.slot, r.id, join(r.raw), join(r.norm));
}

template <class WorldT, class GameDataT>
std::string unequip_reply(WorldT& world, const GameDataT& game_data, const std::vector<std::string>& args) {
    if (args.size() < 3 || args.size() > 4) return "err parse item unequipdirect <slot> | charm <unit id>\n";
    const int slot = slot_of(args[2]);
    if (slot < 0) return "err slot unknown slot " + args[2] + "\n";
    if ((slot == kCharm) != (args.size() == 4)) return "err parse item unequipdirect <slot> | charm <unit id>\n";
    const auto r = unequip(world, game_data, slot, slot == kCharm ? std::atoi(args[3].c_str()) : 0);
    if (!r.ok) return "err " + r.err + "\n";
    return std::format("ok unequipped {} id={} hex={} norm={}\n", slot == kCharm ? std::string("charm") : std::to_string(r.slot), r.id, r.raw[0], r.norm[0]);
}

template <class WorldT, class GameDataT>
std::string wearset_reply(WorldT& world, const GameDataT& game_data, const std::vector<std::string>& all_args) {
    struct Piece { int slot; std::string hex, label; Result result; bool run = false; };
    std::vector<Piece> pieces;
    int identified = -1;
    for (std::size_t i = 2; i < all_args.size(); ++i) {
        const auto& arg = all_args[i];
        if (arg == "identified=1" || arg == "identified=0") { identified = arg.back() - '0'; continue; }
        const auto eq = arg.find('=');
        if (eq == std::string::npos) return "err parse item wearset <slot>=<hex> ... (up to 12)\n";
        Piece piece{ slot_of(arg.substr(0, eq)), arg.substr(eq + 1), arg.substr(0, eq), {} };
        pieces.push_back(std::move(piece));
    }
    if (pieces.empty() || pieces.size() > 12) return "err parse item wearset takes 1 to 12 <slot>=<hex> pieces\n";
    static const int order[] = { 3, 1, 10, 9, 8, 2, 5, 4, 6, 7, kCharm };
    std::set<int> used;
    for (const int slot : order)
        for (auto& piece : pieces) {
            if (piece.slot != slot || piece.run) continue;
            piece.run = true;
            if (slot != kCharm && !used.insert(slot).second) { piece.result = fail("slot", "duplicate in this call"); continue; }
            piece.result = equip(world, game_data, piece.hex, slot, identified);
        }
    std::string out, removed;
    std::vector<std::string> all_removed;
    int applied = 0;
    // removed hexes in application order
    for (const int slot : order) for (const auto& piece : pieces) if (piece.slot == slot && piece.result.ok) for (const auto& hex : piece.result.raw) all_removed.push_back(hex);
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        auto& piece = pieces[i];
        if (piece.slot < 0) piece.result = fail("slot", "unknown slot " + piece.label);
        if (piece.result.ok) { ++applied; out += std::format("piece {} slot={} ok id={} removed={}\n", i, piece.label, piece.result.id, join(piece.result.raw)); }
        else out += std::format("piece {} slot={} err {}\n", i, piece.label, piece.result.err);
    }
    return out + std::format("ok wearset applied={}/{} removed={}\n", applied, pieces.size(), join(all_removed));
}

}  // namespace d2d::client::vault::direct
