// SPDX-License-Identifier: GPL-3.0-or-later
// Lab patch (private fork, branch sandbox-herostats): READ-ONLY hero numbers
// for `dump stats` ("hero"): what the fight code's own model (rules::
// make_fighter, the one Fight::player_fighter feeds) gives the character
// from its gear: block chance with the shield and class base, attack
// rating, the physical damage range per weapon hand with the weapon's own
// enhanced damage, and the damage percent. Same gear sum as
// Fight::player_fighter but with NO passive skills, auras or self states
// (those need the live Fight); a number is absent when its inputs are.
#pragma once

#include "character.hpp"

#include <format>
#include <string>

namespace d2d::game {

struct HeroHand { int slot = 0; std::string code; int min = 0, max = 0, pct = 0; };
struct HeroStats {
    bool ok = false;                 // false: no class gains, nothing computable
    int defense = 0;                 // the panel's (items, dexterity, no skills)
    int block = 0;                   // % with a shield, else 0
    bool shield = false;
    int ar = 0, ar_base = 0, ar_pct = 0;
    int dmgpct = 0;                  // stat 25 summed over the gear (no strength / dexterity bonus)
    std::vector<HeroHand> hands;     // worn weapons: slot 4 right, 5 left
    int bare_min = 1, bare_max = 2;  // fists, when no weapon is worn
};

inline HeroStats hero_stats(const GameData& game_data, const Character& hero) {
    using namespace d2d::d2s;
    HeroStats out;
    if (hero.character_class < 0 || std::size_t(hero.character_class) >= game_data.class_gains.size()) return out;
    const auto& gains = game_data.class_gains[std::size_t(hero.character_class)];
    d2d::rules::StatSum sum{};
    for (const auto& prop : gear_props(game_data, hero.items))
        if (prop.stat >= 0 && std::size_t(prop.stat) < sum.size()) sum[std::size_t(prop.stat)] += prop.value;
    const auto worn_in = [&](int slot) -> const Item* {
        for (const auto& item : hero.items)
            if (item.location == item_location::kEquipped && item.slot == slot && gear_active(item)) return &item;
        return nullptr;
    };
    const auto kind_of = [&](const Item& item) {
        const auto info = game_data.rules.item_info.find(item.code);
        return info == game_data.rules.item_info.end() ? 0 : int(info->second.kind);
    };
    const auto weapon_sum_of = [&](const Item& weapon) {
        d2d::rules::StatSum weapon_sum{};
        auto add = [&](const std::vector<ItemProp>& props) {
            for (const auto& prop : props) if (prop.stat >= 0 && std::size_t(prop.stat) < weapon_sum.size()) weapon_sum[std::size_t(prop.stat)] += prop.value;
        };
        add(weapon.props);
        for (const auto& socketed : weapon.socketed_items) add(socket_props(game_data, weapon, socketed));
        return weapon_sum;
    };
    const Item* shield = nullptr;
    for (const int slot : { body_location::kRightArm, body_location::kLeftArm }) {
        const auto* item = worn_in(slot);
        if (!item) continue;
        const auto base = game_data.rules.item_base.find(item->code);
        if (kind_of(*item) == 1 && base != game_data.rules.item_base.end() && base->second.block > 0) shield = item;
    }
    const auto* boots = worn_in(body_location::kFeet);
    const auto fighter_with = [&](const Item* weapon) {
        return d2d::rules::make_fighter(game_data.rules, weapon, shield, sum, weapon ? weapon_sum_of(*weapon) : d2d::rules::StatSum{}, hero.stats, gains,
                                        int(hero.panel.defense), { 0, 0, 0, 0 }, boots);
    };
    const auto bare = fighter_with(nullptr);
    out.ok = true;
    out.defense = int(hero.panel.defense);
    out.block = bare.block;
    out.shield = shield != nullptr;
    out.ar = bare.attack_rating; out.ar_base = bare.ar_base; out.ar_pct = bare.ar_pct;
    out.dmgpct = int(sum[std::size_t(kDamagePercent)]);
    out.bare_min = bare.min; out.bare_max = bare.max;
    for (const int slot : { body_location::kRightArm, body_location::kLeftArm }) {
        const auto* item = worn_in(slot);
        if (!item || kind_of(*item) != 2) continue;
        const auto fighter = fighter_with(item);
        out.hands.push_back({ slot, item->code, fighter.phys_lo >> 8, fighter.phys_hi >> 8, fighter.phys_pct });
    }
    return out;
}

// `{"defense":N,"block":N,"shield":b,"ar":N,"ar_base":N,"ar_pct":N,"dmgpct":N,
//   "hands":[{"slot":4,"code":"..","min":N,"max":N,"pct":N}],"bare":[1,2]}`
// min / max are before the percentage (weapon base with its own enhanced
// damage plus flat damage); pct is the total percentage (stat 25 plus the
// weapon's strength / dexterity bonus). `null` when not computable.
inline std::string hero_stats_json(const HeroStats& hero) {
    if (!hero.ok) return "null";
    std::string hands = "[";
    for (const auto& hand : hero.hands)
        hands += std::format("{}{{\"slot\":{},\"code\":\"{}\",\"min\":{},\"max\":{},\"pct\":{}}}", hands.size() > 1 ? "," : "", hand.slot, hand.code, hand.min, hand.max, hand.pct);
    hands += "]";
    return std::format("{{\"defense\":{},\"block\":{},\"shield\":{},\"ar\":{},\"ar_base\":{},\"ar_pct\":{},\"dmgpct\":{},\"hands\":{},\"bare\":[{},{}]}}",
                       hero.defense, hero.block, hero.shield ? "true" : "false", hero.ar, hero.ar_base, hero.ar_pct, hero.dmgpct, hands, hero.bare_min, hero.bare_max);
}

}  // namespace d2d::game
