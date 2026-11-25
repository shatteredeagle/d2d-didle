// SPDX-License-Identifier: GPL-3.0-or-later
// devctl `debug` sub-verbs for the hero's stats, skills and items
// (docs/control_channel.md). In name order: a new one goes where it sorts.

#include "debug.hpp"

#include "skills/tree.hpp"

#include <d2s_items.hpp>
#include <item_gen.hpp>
#include <item_price.hpp>
#include <rules.hpp>
#include <skills.hpp>
#include <wear.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <deque>
#include <log.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>

namespace d2d::client {

/**
 * Register character debug commands, including skill-icon coordinates used by input tests. The
 * callbacks operate on this ClientSession and require the owning debug session to remain alive.
 */
void DebugVerbs::add_hero() {
    add("clearinv", [this](const Args& /*args*/) -> Reply {   // empty the inventory grid (tests that need room)
        std::erase_if(session.hero.character.items, [](const auto& item) { return item.location == d2d::d2s::item_location::kStored && item.panel == d2d::d2s::item_panel::kInventory; });
        return std::string("ok\n");
    });
    add("equip", [this](const Args& args) -> Reply {   // a normal <code> in body slot <n>, replacing what's there (tests)
        if (args.size() < 4 || !scene) return std::nullopt;
        auto& items = session.hero.character.items;
        const int slot = std::atoi(args[3].c_str());
        std::erase_if(items, [&](const d2d::d2s::Item& item) { return item.location == d2d::d2s::item_location::kEquipped && item.slot == slot; });
        auto seed = session.world.rng;
        auto item = d2d::rules::generate_item(scene->rules, args[2], 1, 2, session.world.rng, &seed);
        item.location = d2d::d2s::item_location::kEquipped;
        item.slot = std::uint8_t(slot);
        items.push_back(item);
        return std::format("ok quantity={}\n", item.quantity);
    });
    add("give", [this](const Args& args) -> Reply {   // an item <code> [quality] at the player's feet, the area level's
        if (args.size() < 3) return std::nullopt;
        if (args.size() >= 4 && (args[3] == "pack" || args[3] == "belt")) return give_carried(args);   // straight into the pack / belt (debug_lab.cpp)
        const bool unid = std::ranges::find(args.begin() + 3, args.end(), std::string("unid")) != args.end();   // `give <code> [quality] [unid]`: not identified, whatever the quality
        const int quality = args.size() >= 4 && args[3] != "unid" ? std::atoi(args[3].c_str()) : 2;
        if (quality < 0 || quality > 8) return std::string("err quality 0..8 (0 by the item level, 1 low, 2 normal, 3 superior, 4 magic, 5 set, 6 rare, 7 unique, 8 crafted)\n");
        const std::size_t before = session.world.loot.ground.size();
        const int next_before = session.world.loot.next_id;
        session.world.loot.put({ .code = args[2], .quality = quality }, session.hero.player.x, session.hero.player.y, 30,
                            session.world.fight.spawning.game, session.world.now);
        // Loot::land puts nothing on the floor for a code with no ground animation (a type like `bow`, not a base item like `sbw`):
        // without this the reply named the PREVIOUS item's id.
        if (session.world.loot.ground.size() == before || session.world.loot.next_id == next_before) return std::string("err nothing landed: unknown item code or no ground animation\n");
        if (unid) session.world.loot.ground.back().item.identified = false;
        return std::format("ok #{} quality={} identified={}\n", session.world.loot.ground.back().id, quality, session.world.loot.ground.back().item.identified ? 1 : 0);
    });
    add("itemat", [this](const Args& args) -> Reply {   // where carried item <id> sits on screen with the inventory open: its box's middle
        if (args.size() < 3 || !scene) return std::nullopt;
        const auto found = std::ranges::find(session.hero.character.items, std::atoi(args[2].c_str()), &d2d::d2s::Item::id);
        if (found == session.hero.character.items.end()) return std::string("err no such item\n");
        const auto& layout = scene->inv_layout[std::size_t(std::clamp(session.hero.character.character_class, 0, 6))];
        std::array<int, 4> rect{};
        if (found->location == d2d::d2s::item_location::kStored && found->panel == d2d::d2s::item_panel::kInventory) {
            const auto info = scene->rules.item_info.find(found->code);
            const int width = info != scene->rules.item_info.end() ? info->second.width : 1, height = info != scene->rules.item_info.end() ? info->second.height : 1;
            rect = { layout.grid_x + found->column * layout.box_w, layout.grid_y + found->row * layout.box_h, width * layout.box_w, height * layout.box_h };
        } else if (found->location == d2d::d2s::item_location::kEquipped && found->slot >= d2d::d2s::body_location::kFirst && found->slot <= d2d::d2s::body_location::kLast) {
            rect = layout.slots[std::size_t(found->slot)];
        } else return std::string("err not in the inventory panel\n");
        return std::format("ok {} {}\n", rect[0] + rect[2] / 2, rect[1] + rect[3] / 2);
    });
    add("passives", [this](const Args& /*args*/) -> Reply {   // the passives' stats: stat=value[/itype]
        if (!scene) return std::nullopt;
        std::string out = "ok";
        for (const auto& passive : d2d::rules::passive_stats(scene->skills, session.fight.calc_env()))
            out += std::format(" {}={}{}{}", passive.stat, passive.value, passive.itype.empty() ? "" : "/", passive.itype);
        return out + "\n";
    });
    add("pickerat", [this](const Args& args) -> Reply {
        if (args.size() < 3 || !scene || (session.skillbar.picking != 1 && session.skillbar.picking != 2)) return std::string("err open a hand picker first\n");
        const bool left = session.skillbar.picking == 1;
        const int skill = std::atoi(args[2].c_str());
        const auto rows = session.skillbar.rows(left);
        for (std::size_t row = 0; row < rows.size(); ++row)
            for (std::size_t column = 0; column < rows[row].size(); ++column)
                if (rows[row][column].skill == skill) {
                    const auto [pixel_x, pixel_y] = session.skillbar.picker_at(rows, left, int(row), int(column));
                    return std::format("ok {} {}\n", pixel_x + 24, pixel_y - 24);
                }
        return std::string("err no picker entry\n");
    });
    add("points", [this](const Args& args) -> Reply {   // give class skill <id> n points (tests)
        if (args.size() < 4 || !scene) return std::nullopt;
        const auto& ids = scene->skills.class_ids[std::size_t(std::max(session.hero.character.character_class, 0))];
        const auto found = std::ranges::find(ids, std::atoi(args[2].c_str()));
        if (found == ids.end()) return std::string("err not a class skill\n");
        session.hero.character.stats.skills[std::size_t(found - ids.begin())] = std::uint8_t(std::clamp(std::atoi(args[3].c_str()), 0, 99));
        return std::string("ok\n");
    });
    add("skill", [this](const Args& args) -> Reply {   // put skill <id> on the left / right button, if usable
        if (args.size() < 4) return std::nullopt;
        const int id = std::atoi(args[3].c_str());
        const bool left = args[2] == "left";
        if (!session.skillbar.usable(id, left)) return std::string("err not usable\n");
        session.skillbar.choose(left, { id, -1 });
        return std::string("ok\n");
    });
    add("skillat", [this](const Args& args) -> Reply {
        if (args.size() < 3 || !scene) return std::nullopt;
        const int cls = std::max(session.character.character_class, 0);
        const auto& ids = scene->skills.class_ids[std::size_t(cls)];
        const auto found = std::ranges::find(ids, std::atoi(args[2].c_str()));
        if (found == ids.end()) return std::string("err not a class skill\n");
        const auto index = std::size_t(found - ids.begin());
        if (index >= scene->rules.class_skills[std::size_t(cls)].size()) return std::string("err no skill icon\n");
        const auto& entry = scene->rules.class_skills[std::size_t(cls)][index];
        const auto [icon_x, icon_y] = skill_icon_at(entry);
        return std::format("ok {} {} {}\n", entry.page, icon_x + 24, icon_y - 24);
    });
    const auto grant_points = [this](const Args& args) -> Reply {   // grant unspent points
        if (args.size() < 3) return std::nullopt;
        session.hero.character.stats.values[args[1] == "statpts" ? d2d::d2s::kStatPts : d2d::d2s::kSkillPts] = std::atoi(args[2].c_str());
        return std::string("ok\n");
    };
    add("skillpts", grant_points);
    add("stat", [this](const Args& args) -> Reply {   // set character stat <id 0..15> to <value>
        if (args.size() < 4) return std::nullopt;
        const int id = std::atoi(args[2].c_str());
        if (id < 0 || id > 15) return std::string("err stat 0..15\n");
        session.hero.character.stats.values[std::size_t(id)] = std::atoll(args[3].c_str());   // the World's character: the client's follows
        return std::string("ok\n");
    });
    // `paygold <amount> <orderid>` (--vault-pay only, ADR 0029 of the bot repo): take <amount> from the STASH gold (never the purse), once per order id.
    // Answers one JSON line, then `ok`; a repeated id answers paid:0 already:true. Refused: a measured run, amount <= 0, more than the stash holds.
    add("paygold", [this](const Args& args) -> Reply {
        if (args.size() < 4) return std::string("err debug paygold <amount> <orderid>\n");
        if (measured_run()) return std::string("err measured run: paygold is refused\n");
        const std::string& order = args[3];
        const bool id_ok = !order.empty() && order.size() <= 64 && std::ranges::all_of(order, [](const char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.' || c == ':'; });
        if (!id_ok) return std::string("err order id: 1..64 of [A-Za-z0-9._:-]\n");
        char* end = nullptr;
        const long long amount = std::strtoll(args[2].c_str(), &end, 10);
        auto& stats = session.hero.character.stats;
        const std::int64_t before = stats.get(d2d::d2s::kGoldBank);
        static std::deque<std::string> paid_orders;   // the last 256 paid order ids of this process
        if (std::ranges::find(paid_orders, order) != paid_orders.end())
            return std::format("{{\"ok\":true,\"paid\":0,\"already\":true,\"stash_before\":{},\"stash_after\":{},\"order\":\"{}\"}}\nok\n", before, before, order);
        if (end == args[2].c_str() || *end != 0 || amount <= 0) return std::string("err amount: a positive whole number\n");
        if (amount > before) return std::format("err stash: {} asked, the stash holds {}\n", amount, before);
        stats.values[std::size_t(d2d::d2s::kGoldBank)] = before - amount;
        paid_orders.push_back(order);
        if (paid_orders.size() > 256) paid_orders.pop_front();
        d2d::log::info("vault pay: order {} paid {} from the stash ({} -> {})", order, amount, before, before - amount);
        return std::format("{{\"ok\":true,\"paid\":{},\"stash_before\":{},\"stash_after\":{},\"order\":\"{}\"}}\nok\n", amount, before, before - amount, order);
    });
    // `creditgold <amount> <orderid>` (--vault-pay only, ADR 0029 and its sale amendment in the bot repo): ADD <amount> to the STASH gold (never the
    // purse), once per order id: the vault Sell pays the items' vendor value at once. Atomic: it refuses (changes nothing) when the stash would pass
    // its 2,500,000 (FUN_00623460), so the caller splits the sale by the `room` it reads. A repeated id answers credited:0 already:true.
    add("creditgold", [this](const Args& args) -> Reply {
        if (args.size() < 4) return std::string("err debug creditgold <amount> <orderid>\n");
        if (measured_run()) return std::string("err measured run: creditgold is refused\n");
        constexpr std::int64_t kStashGoldMax = 2500000;
        const std::string& order = args[3];
        const bool id_ok = !order.empty() && order.size() <= 64 && std::ranges::all_of(order, [](const char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.' || c == ':'; });
        if (!id_ok) return std::string("err order id: 1..64 of [A-Za-z0-9._:-]\n");
        char* end = nullptr;
        const long long amount = std::strtoll(args[2].c_str(), &end, 10);
        auto& stats = session.hero.character.stats;
        const std::int64_t before = stats.get(d2d::d2s::kGoldBank);
        const std::int64_t room = std::max<std::int64_t>(kStashGoldMax - before, 0);
        static std::deque<std::string> credited_orders;   // the last 256 credited order ids of this process
        if (std::ranges::find(credited_orders, order) != credited_orders.end())
            return std::format("{{\"ok\":true,\"credited\":0,\"already\":true,\"stash_before\":{},\"stash_after\":{},\"room\":{},\"order\":\"{}\"}}\nok\n", before, before, room, order);
        if (end == args[2].c_str() || *end != 0 || amount <= 0) return std::string("err amount: a positive whole number\n");
        if (amount > kStashGoldMax) return std::format("err room: {} asked, the stash holds at most {}\n", amount, kStashGoldMax);
        if (amount > room) return std::format("err room: {} asked, the stash has room for {} ({} of {})\n", amount, room, before, kStashGoldMax);
        stats.values[std::size_t(d2d::d2s::kGoldBank)] = before + amount;
        credited_orders.push_back(order);
        if (credited_orders.size() > 256) credited_orders.pop_front();
        d2d::log::info("vault sale: order {} credited {} to the stash ({} -> {})", order, amount, before, before + amount);
        return std::format("{{\"ok\":true,\"credited\":{},\"stash_before\":{},\"stash_after\":{},\"room\":{},\"order\":\"{}\"}}\nok\n", amount, before, before + amount, room - amount, order);
    });
    add("statpts", grant_points);
    add("unbuilt", [this](const Args& /*args*/) -> Reply {   // class skills no path in Fight takes
        if (!scene) return std::nullopt;
        std::string out;
        for (const auto& skill : scene->skills.rows) {
            if (skill.cls.empty() || skill.id < 0) continue;
            auto& fight = session.fight;
            const bool built = skill_built(skill) || self_cast(skill) || fight.missile_skill(skill) || fight.spot_skill(skill) || fight.summon_skill(skill) || skill.aura
                            || (skill.srvstfunc == d2d::rules::ServerStartFunction::kNone && skill.srvdofunc == d2d::rules::ServerDoFunction::kNone && (skill.passive_stat[0] >= 0 || skill.passive));
            if (!built) out += std::format("{} {} st{} do{}\n", skill.id, skill.name, int(skill.srvstfunc), int(skill.srvdofunc));
        }
        return out + "ok\n";
    });
    add("unid", [this](const Args& /*args*/) -> Reply {   // unidentify every carried item
        for (auto& item : session.hero.character.items) if (item.location == d2d::d2s::item_location::kStored && item.panel == d2d::d2s::item_panel::kInventory) item.identified = false;
        return "ok " + std::to_string(d2d::rules::unidentified(session.hero.character.items)) + "\n";
    });
    add("wear", [this](const Args& /*args*/) -> Reply {   // halve worn items' durability
        for (auto& item : session.hero.character.items) if (item.location == d2d::d2s::item_location::kEquipped) item.durability = d2d::rules::max_durability(item) / 2;
        return std::string("ok\n");
    });
}

}  // namespace d2d::client
