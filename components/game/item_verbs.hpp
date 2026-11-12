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
#include <rules.hpp>

#include <optional>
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

}  // namespace d2d::game::item_verbs
