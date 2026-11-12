// SPDX-License-Identifier: GPL-3.0-or-later
// test-links: game
// Item verbs (item_verbs.hpp): the plan for equip / unequip, then the plan's
// commands through the REAL World (ToCursor, ToBody, ToGrid), must end where the
// plan said; the refusals name the reason and leave the character untouched.
// Two classes (a Sorceress and a Paladin). Skips without the game files.

#include <ai.hpp>
#include <character.hpp>
#include <character_store.hpp>
#include <d2s_items.hpp>
#include <gamedata.hpp>
#include <gamedata_load.hpp>
#include <inventory.hpp>
#include <item_verbs.hpp>
#include <rules.hpp>
#include <world.hpp>

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <string>

using namespace d2d::game;
namespace iv = d2d::game::item_verbs;
namespace loc = d2d::d2s::item_location;
namespace body = d2d::d2s::body_location;

namespace {
d2d::d2s::Item pack(int id, const char* code, int col, int row, bool identified = true) {
    d2d::d2s::Item item;
    item.code = code; item.id = id; item.identified = identified; item.location = loc::kStored;
    item.panel = d2d::d2s::item_panel::kInventory; item.column = col; item.row = row;
    return item;
}
d2d::d2s::Item worn(int id, const char* code, int slot) {
    d2d::d2s::Item item;
    item.code = code; item.id = id; item.identified = true; item.location = loc::kEquipped; item.slot = slot;
    return item;
}
const d2d::d2s::Item* by_id(const World& world, int id) {
    for (const auto& item : world.actor->character.items) if (item.id == id) return &item;
    return nullptr;
}
std::uint32_t g_now = 100 * kTickMs;
// Sends the plan's commands as one client would (they are applied in order on the tick).
void run(World& world, const iv::Plan& plan) {
    std::vector<Order> orders;
    for (const auto& command : plan.commands) orders.push_back({ world.actor->id, command });
    world.tick(orders, g_now, g_now - kTickMs);
    g_now += kTickMs;
}
}  // namespace

int main() try {
    const char* mpq_dir = std::getenv("D2_MPQ_DIR");
    const char* home = std::getenv("HOME");
    const fs::path data_dir = mpq_dir ? fs::path(mpq_dir) : fs::path(home ? home : "") / "Workspace/private/diablo2";
    if (!fs::exists(data_dir / "d2data.mpq")) { std::printf("SKIP: no d2data.mpq in %s\n", data_dir.string().c_str()); return D2D_TEST_SKIPPED; }
    const char* patch = std::getenv("D2_PATCH_INSTALLER");
    auto data = load_game_data(data_dir, patch ? fs::path(patch) : fs::path{}, 0x1234);
    assert(data);

    for (const int cls : { 1 /* Sorceress */, 3 /* Paladin */ }) {
        d2d::rules::Rng rng(7);
        auto made = new_character(*data, cls, "Headless", false, true, rng);
        Character character;
        character.character_class = cls;
        character.name = "Headless";
        character.header = made.header;
        character.stats = made.stats;
        character.items = made.items;
        character.panel = panel_stats(*data, character.header, character.items, character.stats);
        World world(&*data, -1, -1);
        world.enter(character);
        auto& items = world.actor->character.items;
        items.clear();                                    // a clean slate; the ids are ours
        items.push_back(pack(5001, "hax", 0, 0));         // a hand axe
        items.push_back(pack(5002, "hax", 2, 0));         // a second one
        items.push_back(pack(5003, "sst", 4, 0));         // a short staff (two-handed)
        items.push_back(pack(5004, "hax", 6, 0, false));  // not identified
        items.push_back(pack(5005, "plt", 7, 0));         // full plate: 100 strength
        items.push_back(pack(5006, "cap", 0, 4));         // a cap
        items.push_back(worn(5101, "hax", body::kRightArm));
        const auto& tables = data->rules;
        auto plan_eq = [&](int id, int slot) {
            return iv::plan_equip(*data, cls, world.actor->character.items, world.actor->character.stats, world.actor->held, id, slot);
        };

        // Unknown id, unidentified, requirements, a bad slot: named, nothing sent, nothing moved.
        assert(plan_eq(9999, 0).error == "item");
        assert(plan_eq(5004, body::kRightArm).error == "identified");
        assert(plan_eq(5005, 0).error == "requirements");
        assert(plan_eq(5001, body::kHead).error == "slot");
        assert(plan_eq(5101, 0).noop && plan_eq(5101, body::kRightArm).noop);        // already worn
        assert(plan_eq(5101, body::kLeftArm).error == "place");
        for (const char* code : { "hax" }) assert(d2d::rules::info_of(tables, pack(1, code, 0, 0)));

        // Equip a head item into an empty slot: pick, wear, nothing to put back.
        {
            const auto plan = plan_eq(5006, 0);
            assert(plan.error.empty() && plan.slot == body::kHead && plan.displaced < 0 && plan.commands.size() == 2);
            run(world, plan);
            const auto* cap = by_id(world, 5006);
            assert(cap && cap->location == loc::kEquipped && cap->slot == body::kHead && !world.actor->held);
            assert(plan_eq(5006, 0).noop);                                           // idempotent
        }
        // Swap the hand axe: the old one lands in the first free backpack spot, as the plan said.
        {
            const auto plan = plan_eq(5001, body::kRightArm);
            assert(plan.error.empty() && plan.displaced == 5101 && plan.to_col >= 0 && plan.commands.size() == 3);
            run(world, plan);
            const auto* now_worn = by_id(world, 5001);
            const auto* off = by_id(world, 5101);
            assert(now_worn && now_worn->location == loc::kEquipped && now_worn->slot == body::kRightArm);
            assert(off && off->location == loc::kStored && off->column == plan.to_col && off->row == plan.to_row && !world.actor->held);
        }
        // A two-hander over a worn weapon alone is fine (one item comes off); with a shield worn too it is refused.
        {
            const auto staff = plan_eq(5003, body::kRightArm);
            assert(staff.error.empty() && staff.displaced == 5001);                   // one item comes off: fine
            {
                auto shield = worn(5102, "buc", body::kLeftArm);
                items.push_back(shield);
                const auto both = plan_eq(5003, body::kRightArm);
                assert(both.error == "twohand" && both.commands.empty());
                items.pop_back();
            }
        }
        // Another class's item: a Sorceress orb on a Paladin.
        if (cls == 3) { items.push_back(pack(5009, "ob1", 9, 3)); assert(plan_eq(5009, 0).error == "class"); items.pop_back(); }
        // Full backpack: the plan refuses before anything moves.
        {
            items.push_back(pack(5008, "dgr", 9, 0));        // a dagger: smaller than the axe it would replace
            auto before = world.actor->character.items;
            for (int row = 0; row < 4; ++row)
                for (int col = 0; col < 10; ++col) {
                    bool used = false;
                    for (const auto& it : before) {
                        if (it.location != loc::kStored || it.panel != d2d::d2s::item_panel::kInventory) continue;
                        const auto [w, h] = d2d::rules::item_size(tables, it.code);
                        if (it.column <= col && col < it.column + w && it.row <= row && row < it.row + h) used = true;
                    }
                    if (!used) items.push_back(pack(6000 + row * 10 + col, "key", col, row));   // 1x1 fillers
                }
            const auto full = plan_eq(5008, body::kRightArm);
            assert(full.error == "nospace" && full.commands.empty());
            const auto unequip_full = iv::plan_unequip(*data, cls, items, world.actor->held, 5001);
            assert(unequip_full.error == "nospace");
            while (!items.empty() && items.back().id >= 6000) items.pop_back();
        }
        // Unequip: onto the cursor then the first free spot; idempotent; refused with a full hand.
        {
            const auto plan = iv::plan_unequip(*data, cls, items, world.actor->held, 5001);
            assert(plan.error.empty() && plan.commands.size() == 2 && plan.to_col >= 0);
            run(world, plan);
            const auto* off = by_id(world, 5001);
            assert(off && off->location == loc::kStored && off->column == plan.to_col && off->row == plan.to_row && !world.actor->held);
            assert(iv::plan_unequip(*data, cls, items, world.actor->held, 5001).noop);
            assert(iv::plan_unequip(*data, cls, items, world.actor->held, 9999).error == "item");
            std::optional<d2d::d2s::Item> hand = pack(7000, "hax", 0, 0);
            assert(iv::plan_unequip(*data, cls, items, hand, 5006).error == "cursor");
            assert(iv::plan_equip(*data, cls, items, world.actor->character.stats, hand, 5002, 0).error == "cursor");
        }

        // Stage 2 verbs: move, identify, drop, gold. A clean slate again.
        {
            items.clear();
            items.push_back(pack(5201, "hax", 0, 0));
            items.push_back(pack(5202, "hax", 2, 0));
            items.push_back(pack(5203, "hax", 4, 0, false));          // unidentified
            items.push_back(pack(5204, "isc", 7, 0));                  // a Scroll of Identify
            auto stashed = pack(5205, "cap", 0, 0); stashed.panel = d2d::d2s::item_panel::kStash; items.push_back(stashed);
            namespace panels = d2d::d2s::item_panel;
            const auto mv = [&](int id, int panel, int col, int row, bool chest) {
                return iv::plan_move(*data, cls, world.actor->character.expansion, items, world.actor->held, id, panel, col, row, chest);
            };
            assert(mv(9999, 1, 0, 0, true).error == "item");
            assert(mv(5201, 1, 0, 0, true).noop);                                         // already there
            assert(mv(5201, panels::kStash, 0, 3, false).error == "far");                 // the stash only at the chest
            assert(mv(5205, panels::kInventory, 5, 2, false).error == "far");
            assert(mv(5201, 1, 2, 0, true).error == "overlap");                            // would cover the other axe
            assert(mv(5201, 1, 9, 3, true).error == "bounds");
            { const auto a = mv(5202, panels::kStash, -1, -1, true); assert(a.error.empty() && a.to_col >= 0); }
            const auto to_stash = mv(5201, panels::kStash, 0, 3, true);
            assert(to_stash.error.empty() && to_stash.commands.size() == 2);
            run(world, to_stash);
            assert(by_id(world, 5201)->panel == panels::kStash && by_id(world, 5201)->row == 3 && !world.actor->held);
            const auto back = mv(5205, panels::kInventory, 5, 2, true);
            run(world, back);
            assert(by_id(world, 5205)->panel == panels::kInventory && by_id(world, 5205)->column == 5 && by_id(world, 5205)->row == 2);

            // identify: the scroll is used up, the item identified; no tool, no move.
            assert(iv::plan_identify(items, 5201, -1, true).noop);                         // already identified
            assert(iv::plan_identify(items, 5203, 9999, true).error == "notool");
            const auto ident = iv::plan_identify(items, 5203, -1, true);
            assert(ident.error.empty() && ident.displaced == 5204);
            run(world, ident);
            assert(by_id(world, 5203)->identified && !by_id(world, 5204));
            items.push_back(pack(5206, "hax", 6, 3, false));
            assert(iv::plan_identify(items, 5206, -1, true).error == "notool");
            auto tome = pack(5207, "ibk", 8, 0); tome.quantity = 2; items.push_back(tome);
            run(world, iv::plan_identify(items, 5206, -1, true));
            assert(by_id(world, 5206)->identified && by_id(world, 5207)->quantity == 1);

            // drop: leaves the backpack, lands on the ground; not worn, not stash.
            assert(iv::plan_drop(items, world.actor->held, 5201, false).error == "place");   // the stash item
            assert(iv::plan_drop(items, world.actor->held, 5202, true).error == "dead");
            run(world, iv::plan_drop(items, world.actor->held, 5202, false));
            assert(!by_id(world, 5202) && !world.actor->held);

            // gold: the handler's limits named first.
            auto& stats = world.actor->character.stats;
            stats.values[d2d::d2s::kGold] = 1000; stats.values[d2d::d2s::kGoldBank] = 0;
            const auto level = stats.get(d2d::d2s::kLevel);
            assert(iv::plan_gold(stats, true, 500, false).error == "far");
            assert(iv::plan_gold(stats, true, 5000, true).error == "gold");
            assert(iv::plan_gold(stats, true, 0, true).error == "amount");
            const auto dep = iv::plan_gold(stats, true, 600, true);
            assert(dep.bank == 600 && dep.carried == 400);
            run(world, dep);
            assert(stats.get(d2d::d2s::kGold) == 400 && stats.get(d2d::d2s::kGoldBank) == 600);
            stats.values[d2d::d2s::kGold] = level * 10000 - 10; 
            assert(iv::plan_gold(stats, false, 600, true).error == "limit");
            assert(iv::plan_gold(stats, false, 5, true).error.empty());
            run(world, iv::plan_gold(stats, false, 5, true));
            assert(stats.get(d2d::d2s::kGoldBank) == 595);
        }
        std::printf("OK: class %d item verbs\n", cls);
    }
    return 0;
} catch (const std::exception& error) {
    std::printf("FAIL: %s\n", error.what());
    return 1;
}
