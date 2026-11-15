// SPDX-License-Identifier: GPL-3.0-or-later
// test-links: game
// `dump stats` "hero" (hero_stats.hpp): block, attack rating, damage range
// per hand and damage percent, from the fight code's own make_fighter. The
// expected numbers are worked by hand from the formulas in rules/combat.hpp
// (Paladin-like: BlockFactor 30, ToHitFactor 20; clvl 20, str 60, dex 50).
#include <character.hpp>
#include <hero_stats.hpp>

#include <cstdio>

int main() {
    using namespace d2d::d2s;
    d2d::game::GameData data;
    data.class_gains[3].block = 30;
    data.class_gains[3].to_hit = 20;
    d2d::rules::ItemBase sword;
    sword.mindam = 3; sword.maxdam = 10; sword.str_bonus = 100; sword.speed = 0;
    data.rules.item_base["lsd"] = sword;
    data.rules.item_info["lsd"].kind = 2;
    d2d::rules::ItemBase shield;
    shield.block = 30; shield.mindam = 2; shield.maxdam = 4;
    data.rules.item_base["shd"] = shield;
    data.rules.item_info["shd"].kind = 1;

    d2d::game::Character hero;
    hero.character_class = 3;
    hero.stats.values[kLevel] = 20; hero.stats.values[kStr] = 60; hero.stats.values[kDex] = 50;
    hero.panel.defense = 123;
    auto worn = [](const char* code, int slot, std::vector<ItemProp> props) {
        Item item;
        item.code = code;
        item.location = item_location::kEquipped;
        item.slot = slot;
        item.props = std::move(props);
        return item;
    };
    // sword: +40% enhanced damage (18 min, 17 max); shield: block 10, damage 20%, +5 max damage, to-hit 40
    hero.items.push_back(worn("lsd", body_location::kRightArm, { { 18, 0, 40 }, { 17, 0, 40 } }));
    hero.items.push_back(worn("shd", body_location::kLeftArm, { { 20, 0, 10 }, { 25, 0, 20 }, { 22, 0, 5 }, { 19, 0, 40 } }));

    const auto got = d2d::game::hero_stats(data, hero);
    // low 3*140/100 = 4, high 10*140/100 + 5 = 19; pct 20 + 60*100/100 = 80;
    // block (30 + 30 + 10) * (50 - 15) / (20 * 2) = 61; ar 50*5 - 35 + 20 + 40 = 275;
    // fists: 1 and 2 + 5 flat = 7, x1.2 (stat 25 = 20) = 1 and 8
    const char* want = "{\"defense\":123,\"block\":61,\"shield\":true,\"ar\":275,\"ar_base\":275,\"ar_pct\":0,\"dmgpct\":20,"
                       "\"hands\":[{\"slot\":4,\"code\":\"lsd\",\"min\":4,\"max\":19,\"pct\":80}],\"bare\":[1,8]}";
    const auto json = d2d::game::hero_stats_json(got);
    if (json != want) { std::printf("FAIL\n got %s\nwant %s\n", json.c_str(), want); return 1; }

    hero.items.pop_back();                             // no shield: block 0, no gear damage percent
    const auto bare_shield = d2d::game::hero_stats(data, hero);
    if (bare_shield.block != 0 || bare_shield.shield || bare_shield.dmgpct != 0 || bare_shield.ar != 235 || bare_shield.hands.size() != 1
        || bare_shield.hands[0].min != 4 || bare_shield.hands[0].max != 14 || bare_shield.hands[0].pct != 60) {
        std::printf("FAIL no shield: %s\n", d2d::game::hero_stats_json(bare_shield).c_str()); return 1;
    }
    hero.items.clear();                                // nothing worn: no hands
    if (!d2d::game::hero_stats(data, hero).hands.empty() || d2d::game::hero_stats(data, hero).block != 0) return 1;
    hero.character_class = -1;                         // unknown class: not computable, never a default class
    if (d2d::game::hero_stats_json(d2d::game::hero_stats(data, hero)) != "null") return 1;
    std::puts("OK");
    return 0;
}
