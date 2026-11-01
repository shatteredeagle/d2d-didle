// SPDX-License-Identifier: GPL-3.0-or-later
// Lab patch (private fork, branch lab2-stats): READ-ONLY sums of what the
// worn gear, charms, socketed items and set bonuses add to the damage and
// skill-bonus stats, for `dump stats` ("gear"). d2d keeps no player stat
// table past ids 0..15 (Stats::values); these are the item props the
// panel and fight code add up, the same set panel_stats uses.
#pragma once

#include "character.hpp"

#include <algorithm>
#include <format>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace d2d::game {

// Stat ids the drills ask about: 16 enhanced defense, 17/18 enhanced
// damage, 19..25 to-hit/block/damage, 83 +class skills (param class),
// 107 +single skill (param skill), 127 +all skills, 188 +tree (param tab).
inline bool gear_stat_wanted(int stat) {
    return (stat >= 16 && stat <= 25) || stat == 83 || stat == 107 || stat == 127 || stat == 188;
}

// The props of everything that counts as worn (the filter of panel_stats).
inline std::vector<d2d::d2s::ItemProp> gear_props(const GameData& game_data, const std::vector<d2d::d2s::Item>& items) {
    std::vector<d2d::d2s::ItemProp> all;
    auto add = [&](const std::vector<d2d::d2s::ItemProp>& props) { all.insert(all.end(), props.begin(), props.end()); };
    for (const auto& item : items) {
        const bool worn = item.location == d2d::d2s::item_location::kEquipped && item.slot >= d2d::d2s::body_location::kFirst && item.slot <= d2d::d2s::body_location::kLast;
        const bool charm = item.location == d2d::d2s::item_location::kStored && item.panel == d2d::d2s::item_panel::kInventory
                        && (item.code == "cm1" || item.code == "cm2" || item.code == "cm3");
        if ((!worn && !charm) || d2d::rules::broken(item)) continue;
        add(item.props);
        for (const auto& socketed : item.socketed_items) add(socket_props(game_data, item, socketed));
        add(set_bonus_props(game_data, items, item));
    }
    add(set_props(game_data, items));
    return all;
}

// `[{"stat":17,"param":0,"sum":40,"n":2},...]` sorted by stat then param;
// n is the number of props summed.
inline std::string gear_stats_json(const std::vector<d2d::d2s::ItemProp>& props) {
    std::map<std::pair<int, int>, std::pair<long long, int>> sums;
    for (const auto& prop : props) {
        if (!gear_stat_wanted(prop.stat)) continue;
        auto& entry = sums[{ prop.stat, prop.param }];
        entry.first += prop.value;
        ++entry.second;
    }
    std::string out = "[";
    for (const auto& [key, entry] : sums)
        out += std::format("{}{{\"stat\":{},\"param\":{},\"sum\":{},\"n\":{}}}", out.size() > 1 ? "," : "", key.first, key.second, entry.first, entry.second);
    return out + "]";
}

}  // namespace d2d::game
