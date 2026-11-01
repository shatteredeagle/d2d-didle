// SPDX-License-Identifier: GPL-3.0-or-later
// test-links: game
// `dump stats` gear sums (gear_stats.hpp): worn and charm props of the
// damage and skill-bonus stats add up per (stat, param); stored items
// and other stats do not count.
#include <character.hpp>
#include <gear_stats.hpp>

#include <cstdio>

int main() {
    using namespace d2d::d2s;
    auto worn = [](int slot, std::vector<ItemProp> props) {
        Item item;
        item.code = "hax";
        item.location = item_location::kEquipped;
        item.slot = slot;
        item.props = std::move(props);
        return item;
    };
    std::vector<Item> items;
    items.push_back(worn(body_location::kFirst, { { 17, 0, 40 }, { 18, 0, 40 }, { 127, 0, 1 }, { 107, 36, 2 }, { 188, 1, 1 }, { 83, 1, 2 }, { 1, 0, 10 } }));
    items.push_back(worn(body_location::kFirst + 1, { { 17, 0, 20 }, { 107, 36, 1 }, { 107, 37, 3 } }));
    Item stored;                                  // in the pack, not a charm: ignored
    stored.code = "hax";
    stored.location = item_location::kStored;
    stored.props = { { 17, 0, 99 } };
    items.push_back(stored);
    Item charm = stored;                          // a charm in the inventory counts
    charm.code = "cm1";
    charm.panel = item_panel::kInventory;
    charm.props = { { 22, 0, 3 } };
    items.push_back(charm);

    const d2d::game::GameData data;
    const auto json = d2d::game::gear_stats_json(d2d::game::worn_props(data, items));
    const char* want = "[{\"stat\":17,\"param\":0,\"sum\":60,\"n\":2},{\"stat\":18,\"param\":0,\"sum\":40,\"n\":1},"
                       "{\"stat\":22,\"param\":0,\"sum\":3,\"n\":1},{\"stat\":83,\"param\":1,\"sum\":2,\"n\":1},"
                       "{\"stat\":107,\"param\":36,\"sum\":3,\"n\":2},{\"stat\":107,\"param\":37,\"sum\":3,\"n\":1},"
                       "{\"stat\":127,\"param\":0,\"sum\":1,\"n\":1},{\"stat\":188,\"param\":1,\"sum\":1,\"n\":1}]";
    if (json != want) { std::printf("FAIL\n got %s\nwant %s\n", json.c_str(), want); return 1; }
    if (d2d::game::gear_stats_json({}) != "[]") return 1;
    std::puts("OK");
    return 0;
}
