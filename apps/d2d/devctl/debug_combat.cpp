// SPDX-License-Identifier: GPL-3.0-or-later
// devctl `debug minions`, `debug skillstate`, `debug combatlog [n]` of the lab patch set (the d.idle fork only): READ verbs on the
// combat engine (ADR 0022 and 0026 of the bot repo: reads, never CHEATED). Gated by `--read-combat` (implied by `--lab-verbs`),
// listed in `caps` as read.minions, read.skillstate, read.combat-events. Each answers ONE JSON line, then `ok`. Every field is
// marked `visible` (a player sees the same fact on screen) or `hidden` (a number the screen never shows: tests only); the hero
// decides on visible fields only. Nothing here writes game state (the one exception to "reads only" is the journal's own ring).
#include "debug.hpp"

#include "ai.hpp"
#include "session.hpp"

#include <skills.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <string>

namespace d2d::client {

namespace {

std::string json_string(std::string_view text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        if (static_cast<unsigned char>(c) >= 0x20) out += c;
    }
    return out + "\"";
}

const char* kind_name(d2d::game::CombatEvent::Kind kind) {
    using Kind = d2d::game::CombatEvent::Kind;
    switch (kind) {
        case Kind::cast: return "cast";
        case Kind::refuse: return "refuse";
        case Kind::hit: return "hit";
        case Kind::miss: return "miss";
        case Kind::block: return "block";
        case Kind::kill: return "kill";
        case Kind::hurt: return "hurt";
        case Kind::missile_hit: return "missile_hit";
    }
    return "?";
}

// Which of an event's fields a player sees. The kind, who and what skill are on screen (a swing, a death, a block animation,
// a flash on the hero); the numbers (damage, mana paid, life left, the refusal code, blows) are not.
const char* kHitHidden = "\"hidden\":[\"amount\",\"detail\"]";

}  // namespace

void DebugVerbs::add_combat() {
    // `minions`: the hero's summons (Fight::Hero::pets: golems, skeletons, mages, revives, ravens, wolves, vines, hydras, totems,
    // decoy, shadows; NOT the hireling, which is `merc`), one JSON line:
    // {"tick":T,"hero":id,"minions":[{"id","name","owner","skill","life","maxlife","x","y","mode","here","ttl","visible":true,"hidden":["ttl"]}]}
    // x, y in cells as `monsters`; skill is the Skills.txt id that made it; ttl is the ticks of 40 ms left for a timed summon (-1
    // never; hidden: the screen shows no timer). Same list the engine walks for owner == hero (the engine's own `pets`).
    add("minions", [this](const Args& args) -> Reply {
        if (args.size() > 2) return std::string("err usage: debug minions\n");
        auto& world = session.world;
        if (!world.game_data || world.fight.heroes.empty()) return std::string("err not in a game\n");
        const auto& hero = *world.fight.heroes.front();
        std::string rows;
        for (const auto& pet : hero.pets) {
            const auto& monster = pet.monster;
            const long ttl = pet.until == 0 ? -1 : std::max(0L, (long(pet.until) - long(world.now) + 39) / 40);
            if (!rows.empty()) rows += ",";
            rows += std::format("{{\"id\":{},\"name\":{},\"owner\":{},\"skill\":{},\"life\":{},\"maxlife\":{},\"x\":{:.2f},\"y\":{:.2f},\"mode\":{},\"here\":{},\"ttl\":{},\"visible\":true,\"hidden\":[\"ttl\"]}}",
                                monster.id, json_string(monster.npc.name), hero.id, pet.skill, monster.hit_points, monster.stats.hit_points,
                                monster.unit.x, monster.unit.y, json_string(monster.mode), pet.where == session.level ? "true" : "false", ttl);
        }
        return std::format("{{\"tick\":{},\"hero\":{},\"minions\":[{}]}}\nok\n", world.now / 40, hero.id, rows);
    });

    // `skillstate`: one row per skill the hero can use now (the class's own skills with a level, the weapon attack 0), one JSON line:
    // {"tick":T,"class":C,"left":id,"right":id,"skills":[{"id","name","base","level","mana","cooldown","usable","left","right","charges",
    //  "status","visible":[..],"hidden":[..]}]}
    // base: points; level: with the gear's bonuses (the number the skill page shows); mana: whole points the next cast takes;
    // cooldown: ticks of 40 ms until the skill's own delay (Skills.txt `delay`) allows another cast, 0 ready; usable: Fight::skill_status
    // is 0 (or 5, a passive, which is always on); charges: ticks-left-free count of charge-ups held (Barbarian, Assassin), 0 none;
    // status: the engine's refusal code (0 ok, 1 mana, 2 weapon, 3 no row, 4 form, 5 passive, 6 aura, 7 no level, 8 delay).
    add("skillstate", [this](const Args& args) -> Reply {
        if (args.size() > 2) return std::string("err usage: debug skillstate\n");
        auto& world = session.world;
        if (!world.game_data || world.fight.heroes.empty()) return std::string("err not in a game\n");
        world.act_as(world.lead());   // the fight's own per-tick switch; a no-op with one hero
        auto& fight = world.fight;
        const auto& hero = *fight.actor;
        const auto& header = hero.character.header;
        const auto cls = std::size_t(std::clamp(hero.character.character_class, 0, 6));
        const auto& skills = world.game_data->skills;
        std::vector<int> ids{ 0 };
        ids.insert(ids.end(), skills.class_ids[cls].begin(), skills.class_ids[cls].end());
        const auto env = fight.calc_env();
        std::string rows;
        for (const int id : ids) {
            const auto* row = skills.get(id);
            if (!row) continue;
            const int base = fight.skill_base ? fight.skill_base(id) : 0, level = fight.skill_level ? fight.skill_level(id) : 0;
            if (level <= 0 && id != 0) continue;
            const int status = fight.skill_status(id, world.now);
            const int mana = d2d::rules::mana_cost(*row, std::max(level, 1)) >> 8;
            const bool delayed = d2d::rules::eval_calc(skills, row->delay, env, id, std::max(level, 1)) > 0;
            const long cooldown = delayed && world.now < hero.skill_delay ? (long(hero.skill_delay) - long(world.now) + 39) / 40 : 0;
            int held = 0;
            for (const auto& charge : hero.charges) if (charge.skill == id) held += charge.count;
            if (!rows.empty()) rows += ",";
            rows += std::format("{{\"id\":{},\"name\":{},\"base\":{},\"level\":{},\"mana\":{},\"cooldown\":{},\"usable\":{},\"left\":{},\"right\":{},\"charges\":{},\"status\":{},"
                                "\"visible\":[\"id\",\"name\",\"base\",\"level\",\"mana\",\"cooldown\",\"usable\",\"left\",\"right\",\"charges\"],\"hidden\":[\"status\"]}}",
                                id, json_string(row->name), base, level, mana, cooldown, status == 0 || status == 5 ? "true" : "false",
                                int(header.left_skill) == id ? "true" : "false", int(header.right_skill) == id ? "true" : "false", held, status);
        }
        return std::format("{{\"tick\":{},\"class\":{},\"left\":{},\"right\":{},\"skills\":[{}]}}\nok\n", world.now / 40, int(cls), int(header.left_skill), int(header.right_skill), rows);
    });

    // `combatlog [n]`: the last n (default 64, at most 1024) combat events of the journal, oldest first, one JSON line:
    // {"tick":T,"total":N,"events":[{"seq","tick","kind","source","target","skill","by_hero","amount","detail","visible":[..],"hidden":[..]}]}
    // kinds: cast (amount mana paid, detail skill level), refuse (amount the engine's status code), hit (amount whole damage
    // points the unit took, detail its life left), miss, block, kill (detail 1 the hero's credit), hurt (the hero took amount
    // damage from source in detail blows), missile_hit (amount Missiles.txt id, detail the missile's level). The journal records
    // only with --read-combat or --lab-verbs, and only from the start; it is bounded (1024) and nothing reads it but this verb.
    add("combatlog", [this](const Args& args) -> Reply {
        if (args.size() > 3) return std::string("err usage: debug combatlog [n]\n");
        long count = 64;
        if (args.size() == 3) {
            char* end = nullptr;
            count = std::strtol(args[2].c_str(), &end, 10);
            if (args[2].empty() || *end != '\0' || count < 1 || count > long(d2d::game::CombatJournal::kCapacity)) return std::string("err combatlog n 1..1024\n");
        }
        auto& world = session.world;
        std::string rows;
        for (const auto& event : world.fight.journal.last(std::size_t(count))) {
            if (!rows.empty()) rows += ",";
            rows += std::format("{{\"seq\":{},\"tick\":{},\"kind\":\"{}\",\"source\":{},\"target\":{},\"skill\":{},\"by_hero\":{},\"amount\":{},\"detail\":{},"
                                "\"visible\":[\"kind\",\"source\",\"target\",\"skill\",\"by_hero\"],{}}}",
                                event.seq, event.tick, kind_name(event.kind), event.source, event.target, event.skill, event.by_hero ? "true" : "false",
                                event.amount, event.detail, kHitHidden);
        }
        return std::format("{{\"tick\":{},\"total\":{},\"enabled\":{},\"events\":[{}]}}\nok\n", world.now / 40, world.fight.journal.total(),
                           d2d::game::CombatJournal::enabled() ? "true" : "false", rows);
    });
}

}  // namespace d2d::client
