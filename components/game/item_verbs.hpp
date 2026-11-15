// SPDX-License-Identifier: GPL-3.0-or-later
// Item verbs (lab): equip and unequip planned as the commands a client
// sends. The server's own handlers do the work (commands.cpp: ToCursor,
// ToBody, ToGrid -> rules::pick_up / equip / put_in_grid); a plan is those
// commands in order, worked out first on a copy of the character with the
// same rule functions, so a refusal is named before anything moves and
// nothing is ever left in the hand. No rule is repeated here: the checks are
// rules::can_wear, rules::equip, rules::put_in_grid and rules::free_spot.
#pragma once

#include "gamedata.hpp"
#include "inventory.hpp"
#include "item_text.hpp"
#include "protocol.hpp"

#include <d2s_items.hpp>
#include <merc.hpp>
#include <rules.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <tuple>
#include <string>
#include <vector>

namespace d2d::game::item_verbs {

// What a plan says: `commands` to send in order (empty with `error` set, or
// for a no-op), `error` a short code (the same names the bot's click path
// reports), `detail` for a person, `moved` what the reply tells the caller.
struct Plan {
    std::vector<Command> commands;
    std::string error, detail;
    bool noop = false;                    // already done: nothing to send
    int slot = 0;                         // equip: the body slot used
    int displaced = -1;                   // equip: unit id of the item that came off, -1 none
    int to_col = -1, to_row = -1;         // where that item (or the unequipped one) lands in the backpack
    std::int64_t bank = -1, carried = -1; // gold: the balances the commands will leave
};

inline Plan refuse(std::string error, std::string detail = {}) { return Plan{ .error = std::move(error), .detail = std::move(detail) }; }

namespace detail {
inline const d2d::d2s::Item* find(const std::vector<d2d::d2s::Item>& items, int id) {
    const auto found = std::ranges::find(items, id, &d2d::d2s::Item::id);
    return found == items.end() ? nullptr : &*found;
}

// First free backpack spot for `item` on `items` (the player's search order, rules::free_spot).
inline std::pair<int, int> backpack_spot(const GameData& game_data, int cls, const std::vector<d2d::d2s::Item>& items, const d2d::d2s::Item& item) {
    const auto& layout = game_data.inv_layout[std::size_t(cls)];
    std::vector<const d2d::d2s::Item*> placed;
    for (const auto& x : items) if (x.location == d2d::d2s::item_location::kStored && x.panel == d2d::d2s::item_panel::kInventory) placed.push_back(&x);
    const auto [width, height] = d2d::rules::item_size(game_data.rules, item.code);
    return d2d::rules::free_spot(game_data.rules, placed, layout.cols, layout.rows, width, height, true);
}

// Why `item` cannot go on `slot` (can_wear said no); the codes the bot's check reports.
inline Plan why_not_wear(const GameData& game_data, int cls, const d2d::d2s::Item& item, int slot) {
    const auto& tables = game_data.rules;
    const auto* info = d2d::rules::info_of(tables, item);
    if (!info) return refuse("item", "unknown item code");
    if (!item.identified) return refuse("identified", "identify it first");
    const auto type = tables.types.find(info->type);
    if (type == tables.types.end() || slot < d2d::d2s::body_location::kFirst || slot > d2d::d2s::body_location::kLast
        || (type->second.body[0] != slot && type->second.body[1] != slot))
        return refuse("slot", "the item does not fit that slot");
    if (const auto class_code = d2d::rules::type_class(tables, info->type);
        !class_code.empty() && (cls < 0 || cls > 6 || class_code != d2d::rules::kClassCode[std::size_t(cls)]))
        return refuse("class", "another class's item");
    return refuse("requirements", "level, strength or dexterity too low");
}
}  // namespace detail

// Wear backpack item `id` on body slot `slot` (1..10; 0: the one slot it fits,
// else the first empty, else the first). The item that comes off lands in the
// first free backpack spot; no spot, no move (`nospace`).
inline Plan plan_equip(const GameData& game_data, int cls, const std::vector<d2d::d2s::Item>& items, const d2d::d2s::Stats& stats,
                       const std::optional<d2d::d2s::Item>& held, int id, int slot) {
    namespace body = d2d::d2s::body_location;
    const auto& tables = game_data.rules;
    const auto* item = detail::find(items, id);
    if (!item) return refuse("item", "no such item");
    if (item->location == d2d::d2s::item_location::kEquipped) {
        if (slot == 0 || slot == item->slot) return Plan{ .noop = true, .slot = item->slot };
        return refuse("place", "worn: take it off first");
    }
    if (item->location != d2d::d2s::item_location::kStored || item->panel != d2d::d2s::item_panel::kInventory)
        return refuse("place", "only backpack items");
    if (held) return refuse("cursor", "the hand is not empty");
    const auto wear = wearer(game_data, cls, items, stats);
    const int needed = required_level(game_data, *item);
    if (slot == 0) {
        int fit = 0, empty = 0;
        for (int s = body::kFirst; s <= body::kLast; ++s) {
            if (!d2d::rules::can_wear(tables, *item, s, wear, needed)) continue;
            if (!fit) fit = s;
            const bool taken = std::ranges::any_of(items, [&](const auto& x) { return x.location == d2d::d2s::item_location::kEquipped && x.slot == s; });
            if (!taken && !empty) empty = s;
        }
        slot = empty ? empty : fit;
        if (!slot) {                                         // name why from the first slot the type lists
            const auto* info = d2d::rules::info_of(tables, *item);
            const auto type = info ? tables.types.find(info->type) : tables.types.end();
            const int first = type != tables.types.end() ? (type->second.body[0] ? type->second.body[0] : type->second.body[1]) : 0;
            return detail::why_not_wear(game_data, cls, *item, first);
        }
    } else if (!d2d::rules::can_wear(tables, *item, slot, wear, needed)) {
        return detail::why_not_wear(game_data, cls, *item, slot);
    }
    // The same two calls the server makes, on copies.
    auto work = items;
    std::optional<d2d::d2s::Item> hand;
    d2d::rules::pick_up(work, hand, std::size_t(item - items.data()));
    if (!d2d::rules::equip(tables, work, hand, slot, wear, needed)) return refuse("twohand", "a second item would have to come off: take the other hand's item off first");
    Plan plan{ .slot = slot };
    plan.commands = { cmd::ToCursor{ id }, cmd::ToBody{ slot } };
    if (hand) {
        const auto [col, row] = detail::backpack_spot(game_data, cls, work, *hand);
        if (col < 0) return refuse("nospace", "no room in the backpack for the item that comes off");
        plan.displaced = hand->id;
        plan.to_col = col;
        plan.to_row = row;
        plan.commands.push_back(cmd::ToGrid{ d2d::d2s::item_panel::kInventory, col, row });
    }
    return plan;
}

// Take worn item `id` off into the backpack's first free spot.
inline Plan plan_unequip(const GameData& game_data, int cls, const std::vector<d2d::d2s::Item>& items,
                         const std::optional<d2d::d2s::Item>& held, int id) {
    const auto* item = detail::find(items, id);
    if (!item) return refuse("item", "no such item");
    if (item->location == d2d::d2s::item_location::kStored && item->panel == d2d::d2s::item_panel::kInventory)
        return Plan{ .noop = true, .to_col = item->column, .to_row = item->row };
    if (item->location != d2d::d2s::item_location::kEquipped) return refuse("place", "not worn");
    if (held) return refuse("cursor", "the hand is not empty");
    auto work = items;
    std::optional<d2d::d2s::Item> hand;
    d2d::rules::pick_up(work, hand, std::size_t(item - items.data()));
    const auto [col, row] = detail::backpack_spot(game_data, cls, work, *hand);
    if (col < 0) return refuse("nospace", "no room in the backpack");
    Plan plan{ .slot = item->slot, .to_col = col, .to_row = row };
    plan.commands = { cmd::ToCursor{ id }, cmd::ToGrid{ d2d::d2s::item_panel::kInventory, col, row } };
    return plan;
}

// The mercenary as the server's 0x61 handler sees him (commands.cpp, cmd::MercItem): who is hired, alive, and his
// level, strength and dexterity WITH his worn gear (FUN_0062eaf0), plus what he wears. Built by the caller from the World.
struct MercView {
    bool present = false, alive = false, expansion = false;
    int cls = 0, str = 0, dex = 0, level = 0;                 // cls: Hireling.txt Class (271 rogue, 338 guard, 359 wolf, 560/561 barbarian)
    const std::vector<d2d::d2s::Item>* worn = nullptr;        // character.merc_items
};

// The view of the acting player's mercenary, from a World (a template: this header does not include world.hpp). His stats are
// read as commands.cpp's 0x61 handler does: the hireling row's, plus his worn gear (Fight::merc_gear, FUN_0062eaf0).
template <class WorldT>
inline MercView merc_view(const WorldT& world, const GameData& game_data) {
    const auto& actor = *world.actor;
    const auto& header = actor.character.header;
    // A merc that died is gone from the field (`actor.merc` reset) but still hired until revived: header.merc_dead.
    MercView merc{ .present = actor.merc.has_value() || (header.merc_dead && header.merc_seed != 0),
                   .alive = actor.merc && actor.merc->hit_points > 0 && !header.merc_dead && !world.fight.dead(),
                   .expansion = actor.character.expansion, .worn = &actor.character.merc_items };
    if (merc.present && merc.alive) {
        const auto gear = world.fight.merc_gear();
        const auto* hireling = d2d::rules::hireling_row(game_data.rules, int(actor.character.header.merc_type), actor.merc_st.level);
        merc.cls = hireling ? hireling->cls : 0;
        merc.level = actor.merc_st.level;
        merc.str = int(actor.merc_st.str + gear.sum[std::size_t(d2d::d2s::kStr)]);
        merc.dex = int(actor.merc_st.dex + gear.sum[std::size_t(d2d::d2s::kDex)]);
    }
    return merc;
}

// Body slot of a mercenary slot name (the wire names of `item merc-unequip`); 0 for anything else.
inline int merc_slot_of(const std::string& name) {
    namespace body = d2d::d2s::body_location;
    if (name == "head") return body::kHead;
    if (name == "torso") return body::kTorso;
    if (name == "rhand") return body::kRightArm;
    if (name == "lhand") return body::kLeftArm;
    return 0;
}

namespace detail {
// The refusals every mercenary verb shares, in the order the server's own checks come: classic game, no hire, dead.
inline std::string merc_gate(const MercView& merc) {
    if (!merc.present || !merc.worn) return "no mercenary is with you";
    if (!merc.expansion) return "mercenary gear needs an expansion character";
    return {};
}
}  // namespace detail

// Give backpack item `id` to the mercenary: ToCursor, then 0x61 slot 0 (FUN_0054d430). The server's rule picks the
// slot (rules::merc_slot, the same call and the same stats); what he wore there comes into the hand and goes to the
// first free backpack spot. A potion is never fed (the server would drink it): it is refused `merctype`.
// Codes beyond the hero verbs': `merc` (none hired, or classic), `dead`, `merctype` (his type cannot carry it),
// `broken`.
inline Plan plan_merc_equip(const GameData& game_data, int cls, const std::vector<d2d::d2s::Item>& items,
                            const std::optional<d2d::d2s::Item>& held, const MercView& merc, int id) {
    namespace body = d2d::d2s::body_location;
    const auto& tables = game_data.rules;
    if (const auto why = detail::merc_gate(merc); !why.empty()) return refuse("merc", why);
    if (!merc.alive) return refuse("dead", "the mercenary is dead");
    const auto* item = detail::find(items, id);
    if (!item) return refuse("item", "no such item");
    if (item->location != d2d::d2s::item_location::kStored || item->panel != d2d::d2s::item_panel::kInventory)
        return refuse("place", "only backpack items");
    if (held) return refuse("cursor", "the hand is not empty");
    if (!d2d::rules::info_of(tables, *item)) return refuse("item", "unknown item code");
    if (!item->identified) return refuse("identified", "identify it first");
    if (item->max_durability > 0 && item->durability == 0) return refuse("broken", "a broken item");
    constexpr int kAny = 9999;                                  // the type test: stats out of the way
    if (d2d::rules::merc_slot(tables, *item, merc.cls, kAny, kAny, kAny) == 0)
        return refuse("merctype", "this mercenary's type does not carry that item");
    const int slot = d2d::rules::merc_slot(tables, *item, merc.cls, merc.str, merc.dex, merc.level);
    if (slot == 0) return refuse("requirements", "his level, strength or dexterity is too low");
    // The two server steps on copies: the item leaves the pack, what he wore there comes back into the hand.
    auto work = items;
    std::optional<d2d::d2s::Item> hand;
    d2d::rules::pick_up(work, hand, std::size_t(item - items.data()));
    Plan plan{ .slot = slot };
    plan.commands = { cmd::ToCursor{ id }, cmd::MercItem{ 0 } };
    if (const auto off = std::ranges::find(*merc.worn, slot, &d2d::d2s::Item::slot); off != merc.worn->end()) {
        const auto [col, row] = detail::backpack_spot(game_data, cls, work, *off);
        if (col < 0) return refuse("nospace", "no room in the backpack for the item that comes off");
        plan.displaced = off->id;
        plan.to_col = col;
        plan.to_row = row;
        plan.commands.push_back(cmd::ToGrid{ d2d::d2s::item_panel::kInventory, col, row });
    }
    return plan;
}

// Take what the mercenary wears in `slot` (a body slot: head 1, torso 3, right 4, left 5) into the first free backpack
// spot: 0x61 with that slot and an empty hand, then ToGrid. The slot's item id is `displaced` in the answer.
inline Plan plan_merc_unequip(const GameData& game_data, int cls, const std::vector<d2d::d2s::Item>& items,
                              const std::optional<d2d::d2s::Item>& held, const MercView& merc, int slot) {
    if (const auto why = detail::merc_gate(merc); !why.empty()) return refuse("merc", why);
    if (!merc.alive) return refuse("dead", "the mercenary is dead");
    if (slot != d2d::d2s::body_location::kHead && slot != d2d::d2s::body_location::kTorso && slot != d2d::d2s::body_location::kRightArm
        && slot != d2d::d2s::body_location::kLeftArm) return refuse("slot", "a mercenary slot is head, torso, rhand or lhand");
    const auto off = std::ranges::find(*merc.worn, slot, &d2d::d2s::Item::slot);
    if (off == merc.worn->end()) return refuse("place", "he wears nothing there");
    if (held) return refuse("cursor", "the hand is not empty");
    const auto [col, row] = detail::backpack_spot(game_data, cls, items, *off);
    if (col < 0) return refuse("nospace", "no room in the backpack");
    Plan plan{ .slot = slot, .displaced = off->id, .to_col = col, .to_row = row };
    plan.commands = { cmd::MercItem{ slot }, cmd::ToGrid{ d2d::d2s::item_panel::kInventory, col, row } };
    return plan;
}

// Put pack, stash or cube item `id` at (col, row) of `panel` (1 inventory, 4 cube, 5 stash). The stash is only
// reachable from the chest (`at_chest`: the same 2 cell test the stash panel opens with); a move that would swap with
// another item is refused, so the hand is never left holding something.
inline Plan plan_move(const GameData& game_data, int cls, bool expansion, const std::vector<d2d::d2s::Item>& items,
                      const std::optional<d2d::d2s::Item>& held, int id, int panel, int col, int row, bool at_chest) {
    namespace panels = d2d::d2s::item_panel;
    const auto* item = detail::find(items, id);
    if (!item) return refuse("item", "no such item");
    if (item->location != d2d::d2s::item_location::kStored) return refuse("place", item->location == d2d::d2s::item_location::kEquipped ? "worn: use item unequip" : "not in a grid");
    if (panel != panels::kInventory && panel != panels::kCube && panel != panels::kStash) return refuse("place", "panel must be inventory, cube or stash");
    if ((panel == panels::kStash || item->panel == panels::kStash) && !at_chest) return refuse("far", "the stash opens only at the chest");
    if (item->panel == panel && item->column == col && item->row == row) return Plan{ .noop = true, .to_col = col, .to_row = row };
    if (held) return refuse("cursor", "the hand is not empty");
    const auto& layout = panel == panels::kInventory ? game_data.inv_layout[std::size_t(cls)] : panel == panels::kCube ? game_data.cube_layout
                       : game_data.stash_layout[expansion ? 1 : 0];
    const auto [width, height] = d2d::rules::item_size(game_data.rules, item->code);
    if (col < 0 && row < 0) {                                  // -1 -1: the first free spot, the player's search order
        std::vector<const d2d::d2s::Item*> placed;
        for (const auto& x : items) if (&x != item && x.location == d2d::d2s::item_location::kStored && x.panel == panel) placed.push_back(&x);
        std::tie(col, row) = d2d::rules::free_spot(game_data.rules, placed, layout.cols, layout.rows, width, height, true);
        if (col < 0) return refuse("nospace", "no room there");
    }
    if (col < 0 || row < 0 || col + width > layout.cols || row + height > layout.rows) return refuse("bounds", "outside the grid");
    if (panel == panels::kCube && item->code == "box") return refuse("place", "the cube cannot go in itself");
    auto work = items;
    std::optional<d2d::d2s::Item> hand;
    d2d::rules::pick_up(work, hand, std::size_t(item - items.data()));
    if (!d2d::rules::put_in_grid(game_data.rules, work, hand, panel, layout.cols, layout.rows, col, row)) return refuse("overlap", "it would cover two items");
    if (hand) return refuse("overlap", "another item is there: move it first");
    Plan plan{ .to_col = col, .to_row = row };
    plan.commands = { cmd::ToCursor{ id }, cmd::ToGrid{ panel, col, row } };
    return plan;
}

// Identify unidentified item `id` with scroll or tome `with` (-1: a tome with charges, else a loose scroll), as
// IdentifyWith does (FUN_00561ed0: an isc is used up, an ibk loses a charge). A stash item needs the chest.
inline Plan plan_identify(const std::vector<d2d::d2s::Item>& items, int id, int with, bool at_chest) {
    namespace panels = d2d::d2s::item_panel;
    const auto* item = detail::find(items, id);
    if (!item) return refuse("item", "no such item");
    if (item->identified) return Plan{ .noop = true };
    if (item->location == d2d::d2s::item_location::kStored && item->panel == panels::kStash && !at_chest) return refuse("far", "the stash opens only at the chest");
    if (item->location != d2d::d2s::item_location::kStored && item->location != d2d::d2s::item_location::kEquipped) return refuse("place", "not in a grid or worn");
    const auto usable = [&](const d2d::d2s::Item& tool) {
        return tool.location == d2d::d2s::item_location::kStored && tool.panel == panels::kInventory && (tool.code == "isc" || (tool.code == "ibk" && tool.quantity > 0));
    };
    const d2d::d2s::Item* tool = nullptr;
    if (with >= 0) {
        tool = detail::find(items, with);
        if (!tool || tool == item || !usable(*tool)) return refuse("notool", "that is not a Scroll of Identify or a Tome with charges in the backpack");
    } else {
        for (const char* code : { "ibk", "isc" })
            for (const auto& x : items) if (!tool && x.code == code && usable(x)) tool = &x;
        if (!tool) return refuse("notool", "no Scroll or Tome of Identify in the backpack");
    }
    Plan plan;
    plan.commands = { cmd::IdentifyWith{ tool->id, id } };
    plan.displaced = tool->id;                       // the tool used
    return plan;
}

// Drop backpack item `id` at the hero's feet (ToCursor, Drop: FUN_0054ab40, refused while dead).
inline Plan plan_drop(const std::vector<d2d::d2s::Item>& items, const std::optional<d2d::d2s::Item>& held, int id, bool dead) {
    const auto* item = detail::find(items, id);
    if (!item) return refuse("item", "no such item");
    if (dead) return refuse("dead", "not while dead");
    if (item->location != d2d::d2s::item_location::kStored || item->panel != d2d::d2s::item_panel::kInventory) return refuse("place", "only backpack items");
    if (held) return refuse("cursor", "the hand is not empty");
    Plan plan;
    plan.commands = { cmd::ToCursor{ id }, cmd::Drop{ id } };
    return plan;
}

// Gold to or from the stash (FUN_00564d50): the same limits as the handler, named before anything is sent.
inline Plan plan_gold(const d2d::d2s::Stats& stats, bool deposit, std::int64_t amount, bool at_chest) {
    using namespace d2d::d2s;
    constexpr std::int64_t kStashGoldMax = 2500000;
    if (!at_chest) return refuse("far", "the stash opens only at the chest");
    if (amount <= 0) return refuse("amount", "a positive amount");
    const std::int64_t carried = stats.get(kGold), bank = stats.get(kGoldBank);
    Plan plan;
    plan.commands = { cmd::StashGold{ int(amount), deposit } };
    if (deposit) {
        if (amount > carried) return refuse("gold", "not that much carried");
        const std::int64_t moved = std::min(amount, std::max<std::int64_t>(kStashGoldMax - bank, 0));
        if (moved <= 0) return refuse("full", "the stash holds 2,500,000");
        plan.bank = bank + moved; plan.carried = carried - moved;
    } else {
        if (amount > bank) return refuse("gold", "not that much in the stash");
        if (carried + amount > stats.get(kLevel) * 10000) return refuse("limit", "you carry at most level x 10,000 gold");
        plan.bank = bank - amount; plan.carried = carried + amount;
    }
    return plan;
}

}  // namespace d2d::game::item_verbs
