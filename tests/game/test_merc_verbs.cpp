// SPDX-License-Identifier: GPL-3.0-or-later
// test-links: game
// Mercenary item verbs (item_verbs.hpp: plan_merc_equip / plan_merc_unequip): the plan, then its commands through the
// REAL World (ToCursor, 0x61 MercItem, ToGrid), must end where the plan said, for three hireling types (a Rogue Scout 271
// with a bow, a Desert Guard 338 with a spear, an Iron Wolf 359 with a shield in the left hand); equip then unequip puts
// the gear back; the refusals (no merc, dead, classic, wrong type, requirements, unidentified, broken, cursor, nospace)
// name the reason and move nothing; the plan's commands and a hand-written command sequence end the same.
// Skips without the game files.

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
#include <set>
#include <string>
#include <tuple>

using namespace d2d::game;
namespace iv = d2d::game::item_verbs;
namespace loc = d2d::d2s::item_location;
namespace body = d2d::d2s::body_location;

namespace {
d2d::d2s::Item pack(int id, const char* code, int col, int row) {
    d2d::d2s::Item item;
    item.code = code; item.id = id; item.identified = true; item.location = loc::kStored;
    item.panel = d2d::d2s::item_panel::kInventory; item.column = col; item.row = row;
    return item;
}
d2d::d2s::Item merc_worn(int id, const char* code, int slot) {
    d2d::d2s::Item item;
    item.code = code; item.id = id; item.identified = true; item.location = loc::kEquipped; item.slot = slot;
    return item;
}
const d2d::d2s::Item* in(const std::vector<d2d::d2s::Item>& items, int id) {
    for (const auto& item : items) if (item.id == id) return &item;
    return nullptr;
}
std::uint32_t g_now = 100 * kTickMs;
void run(World& world, const std::vector<Command>& commands) {
    std::vector<Order> orders;
    for (const auto& command : commands) orders.push_back({ world.actor->id, command });
    world.tick(orders, g_now, g_now - kTickMs);
    g_now += kTickMs;
}
// Where everything is, without backpack positions (a put-back may pick another free spot).
using State = std::set<std::tuple<int, int, int, int>>;   // id, location, slot, in the merc's list (1) or not (0)
State state_of(const World& world) {
    State out;
    for (const auto& item : world.actor->character.items) out.insert({ item.id, item.location, item.slot, 0 });
    for (const auto& item : world.actor->character.merc_items) out.insert({ item.id, item.location, item.slot, 1 });
    return out;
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

    const auto hireling_id = [&](int merc_class) {
        for (const auto& row : data->rules.hirelings) if (row.version == 100 && row.cls == merc_class) return int(row.id);
        std::printf("FAIL: no hireling row of class %d\n", merc_class);
        std::exit(1);
    };

    for (const int merc_class : { 271, 338, 359 }) {
        d2d::rules::Rng rng(7);
        auto made = new_character(*data, 3 /* Paladin */, "Headless", false, true, rng);
        Character character;
        character.character_class = 3;
        character.name = "Headless";
        character.header = made.header;
        character.stats = made.stats;
        character.items = made.items;
        character.panel = panel_stats(*data, character.header, character.items, character.stats);
        character.header.merc_type = std::uint16_t(hireling_id(merc_class));
        character.header.merc_seed = 7;
        character.header.merc_dead = false;
        World world(&*data, -1, -1);
        world.enter(character);
        world.actor->character.expansion = true;
        world.spawn_merc();
        assert(world.actor->merc);
        auto& items = world.actor->character.items;
        auto& worn = world.actor->character.merc_items;
        items.clear(); worn.clear();
        // What this type may carry (a main weapon or shield), and what it may not.
        const char* mine = merc_class == 271 ? "sbw" : merc_class == 338 ? "spr" : "buc";
        const char* foreign = merc_class == 271 ? "spr" : "sbw";                 // a spear for the Rogue, a bow for the others
        const int hand = merc_class == 359 ? body::kLeftArm : body::kRightArm;
        const char* hand_name = merc_class == 359 ? "lhand" : "rhand";
        items.push_back(pack(5001, mine, 0, 0));
        items.push_back(pack(5002, "cap", 3, 0));                                // a helm: every type
        items.push_back(pack(5003, foreign, 5, 0));
        items.push_back(pack(5004, "plt", 7, 0));                                // full plate: more strength than any hireling has
        items.push_back(pack(5005, "hp1", 0, 4));                                 // a potion: never fed by the verb
        auto raw = pack(5006, "skp", 3, 2); raw.identified = false; items.push_back(raw);
        auto broken = pack(5007, "cap", 5, 4); broken.max_durability = 12; broken.durability = 0; items.push_back(broken);
        const auto view = [&] { return iv::merc_view(world, *data); };
        const auto equip = [&](int id) { return iv::plan_merc_equip(*data, 3, items, world.actor->held, view(), id); };
        const auto unequip = [&](int slot) { return iv::plan_merc_unequip(*data, 3, items, world.actor->held, view(), slot); };

        // The view is the server's own reading of the hireling.
        assert(view().present && view().alive && view().cls == merc_class && view().level >= 1);

        // Refusals: named, nothing sent, nothing moved.
        const auto before = state_of(world);
        assert(equip(9999).error == "item");
        assert(equip(5003).error == "merctype");                                 // the other type's weapon
        assert(equip(5005).error == "merctype");                                 // a potion is not gear
        assert(equip(5004).error == "requirements");                             // plate: his strength
        assert(equip(5006).error == "identified");
        assert(equip(5007).error == "broken");
        assert(equip(5001).commands.size() == 3 - 1 && equip(5001).error.empty()); // no worn item there: ToCursor, 0x61
        assert(unequip(body::kHead).error == "place");                           // nothing worn
        assert(iv::plan_merc_unequip(*data, 3, items, world.actor->held, view(), 0).error == "slot");
        assert(iv::merc_slot_of("neck") == 0 && iv::merc_slot_of("torso") == body::kTorso);
        {
            std::optional<d2d::d2s::Item> in_hand = pack(7000, "hax", 0, 0);
            assert(iv::plan_merc_equip(*data, 3, items, in_hand, view(), 5002).error == "cursor");
        }
        {
            auto gone = view(); gone.present = false;
            assert(iv::plan_merc_equip(*data, 3, items, world.actor->held, gone, 5002).error == "merc");
            assert(iv::plan_merc_unequip(*data, 3, items, world.actor->held, gone, body::kHead).error == "merc");
            auto classic = view(); classic.expansion = false;
            assert(iv::plan_merc_equip(*data, 3, items, world.actor->held, classic, 5002).error == "merc");
            auto dead = view(); dead.alive = false;
            assert(iv::plan_merc_equip(*data, 3, items, world.actor->held, dead, 5002).error == "dead");
            assert(iv::plan_merc_unequip(*data, 3, items, world.actor->held, dead, body::kHead).error == "dead");
        }
        assert(state_of(world) == before);

        // Equip a helm and the type's weapon: both land, the pack loses them.
        for (const int id : { 5002, 5001 }) {
            const auto plan = equip(id);
            assert(plan.error.empty() && plan.displaced < 0 && plan.commands.size() == 2);
            run(world, plan.commands);
            const auto* on = in(worn, id);
            assert(on && on->location == loc::kEquipped && on->slot == plan.slot && !in(items, id) && !world.actor->held);
        }
        assert(in(worn, 5002)->slot == body::kHead && in(worn, 5001)->slot == hand);
        // A dead merc is refused whatever his gear; so is the verb with a hand full.
        world.actor->merc->hit_points = 0;
        assert(view().alive == false && unequip(body::kHead).error == "dead");
        world.actor->merc->hit_points = 10;
        // Swap the helm: the old one lands in the first free backpack spot, as the plan said; then back.
        items.push_back(pack(5010, "skp", 9, 0));
        {
            const auto swap = equip(5010);
            assert(swap.error.empty() && swap.displaced == 5002 && swap.to_col >= 0 && swap.commands.size() == 3);
            run(world, swap.commands);
            const auto* off = in(items, 5002);
            assert(in(worn, 5010) && off && off->location == loc::kStored && off->column == swap.to_col && off->row == swap.to_row && !world.actor->held);
        }
        // Unequip by slot name: the weapon goes into the pack where the plan said; equip puts it back: the gear is as before.
        {
            const auto start = state_of(world);
            const auto off_plan = unequip(iv::merc_slot_of(hand_name));
            assert(off_plan.error.empty() && off_plan.displaced == 5001 && off_plan.commands.size() == 2);
            run(world, off_plan.commands);
            const auto* off = in(items, 5001);
            assert(off && off->location == loc::kStored && off->column == off_plan.to_col && off->row == off_plan.to_row && !in(worn, 5001));
            const auto on_plan = equip(5001);
            assert(on_plan.error.empty());
            run(world, on_plan.commands);
            assert(state_of(world) == start);
        }
        // The plan and the hand-written sequence (what a client sends: pick up, give, put the old one down) end the same.
        {
            const auto plan = equip(5010);                                       // already worn: not in the pack
            assert(plan.error == "item");
            items.push_back(pack(5011, "skp", 5, 6));
            const auto plan2 = equip(5011);
            assert(plan2.error.empty());
            const auto at = plan2.commands;
            assert(std::holds_alternative<cmd::ToCursor>(at[0]) && std::holds_alternative<cmd::MercItem>(at[1]) && std::get<cmd::MercItem>(at[1]).slot == 0);
            run(world, { cmd::ToCursor{ 5011 }, cmd::MercItem{ 0 }, std::get<cmd::ToGrid>(at[2]) });
            const auto manual = state_of(world);
            run(world, unequip(body::kHead).commands);                           // 5011 off again
            run(world, equip(5011).commands);                                    // and by the plan
            assert(state_of(world) == manual);
        }
        // A full backpack: take-off is refused; a swap whose old item is bigger than the freed room too.
        {
            items.clear();
            worn.clear();
            worn.push_back(merc_worn(5201, merc_class == 271 ? "lbw" : merc_class == 338 ? "pik" : "kit", hand));
            items.push_back(pack(5202, merc_class == 271 ? "sbw" : merc_class == 338 ? "spr" : "buc", 0, 0));
            const auto filled = [&] {
                for (int row = 0; row < 4; ++row)
                    for (int col = 0; col < 10; ++col) {
                        bool used = false;
                        for (const auto& it : items) {
                            if (it.location != loc::kStored || it.panel != d2d::d2s::item_panel::kInventory) continue;
                            const auto [w, h] = d2d::rules::item_size(data->rules, it.code);
                            if (it.column <= col && col < it.column + w && it.row <= row && row < it.row + h) used = true;
                        }
                        if (!used) items.push_back(pack(6000 + row * 10 + col, "key", col, row));
                    }
            };
            filled();
            assert(unequip(hand).error == "nospace");
            if (merc_class != 338) assert(equip(5202).error == "nospace");       // the bigger old weapon cannot go into the freed room
            assert(world.actor->held == std::nullopt);
        }
        std::printf("OK: merc class %d verbs\n", merc_class);
    }
    return 0;
} catch (const std::exception& error) {
    std::printf("FAIL: %s\n", error.what());
    return 1;
}
