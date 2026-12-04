// SPDX-License-Identifier: GPL-3.0-or-later
// devctl `debug` sub-verbs for the level: where things are, warps, tiles, light and weather
// (docs/control_channel.md). In name order: a new one goes where it sorts.
#include "debug.hpp"

#include "panels/automap_reveal.hpp"
#include "panels/panels.hpp"
#include "session.hpp"

#include <d2s_items.hpp>
#include <drlg.hpp>
#include <dt1.hpp>
#include <level.hpp>
#include <light.hpp>
#include <object_ids.hpp>
#include <outdoor_data.hpp>

#include <algorithm>
#include <climits>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace d2d::client {

void DebugVerbs::add_level() {
    add("automap", [this](const Args& /*args*/) -> Reply {   // reveal the whole level
        if (!scene || !session.level || !session.world.game_data) return std::nullopt;
        if (!automap_all(*scene, *session.world.game_data, *session.level, session.automap, session.automap_reveal))
            return std::string("err rooms not ready\n");
        return "ok " + std::to_string(session.automap.cells.size()) + "\n";
    });
    add("blocked", [this](const Args& args) -> Reply {   // can a unit stand at (x, y)?
        if (args.size() < 4 || !session.level) return std::nullopt;
        return std::format("ok {}\n", int(session.level->unit_blocked(std::strtof(args[2].c_str(), nullptr),
                                                               std::strtof(args[3].c_str(), nullptr))));
    });
    add("collision", [](const Args& /*args*/) -> Reply {   // draw the collision grid over the level, or stop
        g_debug_collision = !g_debug_collision;
        return std::string(g_debug_collision ? "ok on\n" : "ok off\n");
    });
    add("critters", [this](const Args& /*args*/) -> Reply {   // the client's critters: MonStats row, cell, walking, marked
        std::string out;
        for (const auto& critter : session.critters) out += std::format("{}\t{:.2f}\t{:.2f}\t{}\t{}\n", critter.row, critter.x, critter.y, critter.walking ? 1 : 0, critter.marked ? 1 : 0);
        return out + "ok\n";
    });
    add("day", [this](const Args& args) -> Reply {   // the time of day: `debug day [degrees]`
        auto& day = session.world.day;
        if (args.size() >= 3) {
            const int deg = ((std::atoi(args[2].c_str()) % 360) + 360) % 360;
            day.time = deg * d2d::rules::kDayScale;
            day.phase = 2;                           // the last phase to start by then
            for (int period = 0; period < 6; ++period) {
                const int start = d2d::rules::kDay[std::size_t(period)].start;
                if (start <= deg && start > d2d::rules::kDay[std::size_t(day.phase)].start) day.phase = period;
            }
        }
        return "ok phase=" + std::to_string(day.phase) + " time=" + std::to_string(day.time) + " intensity=" + std::to_string(day.intensity()) + "\n";
    });
    // `debug doors [level]` (read-only): every door of the current level AND of the levels linked past its edges (Level::nearby), one
    // TSV row each, then `ok doors=<n> total=<n> truncated=<0|1> owners=<id>:<n>,...`. A door belongs to the level whose object list holds it
    // (the Cathedral's door to the Inner Cloister is the Inner Cloister's), so the owner is the first column. Built doors are made objects
    // (`npc` index into that level's object list); the others are DS1 object presets of a room not up (mode `unbuilt`). Columns:
    //   door owner via(self|near) npc unit class kind cx cy sx sy WxH orient mode built room room_up locked hidden pair
    // cx cy: cells in the OWNER's frame (as `presets`); sx sy: subtile in the CURRENT level's frame (owner cells * 5 + its offset), the
    // frame `debug blocked` answers in; WxH: the footprint in subtiles (objects.txt SizeX x SizeY); orient h (wider than tall), v, sq;
    // mode: the object mode (NU OP ON S1..S5; S4 is locked) as World::doors holds it; room_up: the room is in play; pair: the ids of the
    // other levels (current included) whose rectangle lies within 3 cells of the door ("-" none). `level` keeps only that owner's doors.
    // Output is capped at kMaxRows rows (a row is about 100 bytes, no line exceeds a few hundred), `truncated=1` when more existed.
    add("doors", [this](const Args& args) -> Reply {
        if (!session.level || !session.world.game_data) return std::nullopt;
        namespace fn = d2d::rules::operate_fn;
        constexpr int kMaxRows = 400;
        const int only = args.size() >= 3 ? std::atoi(args[2].c_str()) : -1;
        const auto& game_data = *session.world.game_data;
        const auto builder = game_data.builder;
        const auto is_door_fn = [](int operate) { return operate == fn::kDoor || operate == fn::kTrapDoor || operate == fn::kSecretDoor || operate == fn::kSlimeDoor || operate == fn::kGate; };
        struct Owner { const d2d::game::Level* level; int dx, dy; };
        std::vector<Owner> owners{ { session.level, 0, 0 } };
        for (const auto& neighbour : session.level->nearby) owners.push_back({ neighbour.level, neighbour.dx, neighbour.dy });
        std::string out;
        int rows = 0, total = 0;
        std::string counts;
        for (const auto& owner : owners) {
            const auto& level = *owner.level;
            if (only >= 0 && level.id != only) continue;
            const auto& spawning = session.world.fight.spawning;
            const auto state = spawning.levels.find(&level);
            std::vector<bool> up(level.rooms.size(), false);
            if (state != spawning.levels.end())
                for (const auto came_up : state->second.order)
                    if (came_up < up.size()) up[came_up] = true;
            const bool current = &level == session.level;
            int owned = 0;
            const auto emit = [&](int npc_index, int unit_index, int object_class, int kind_fn, float cell_x, float cell_y, int size_x, int size_y, std::string_view mode, bool built, int room, bool hidden) {
                ++total; ++owned;
                if (rows >= kMaxRows) return;
                ++rows;
                const char* kind = kind_fn == fn::kTrapDoor ? "trapdoor" : kind_fn == fn::kSecretDoor ? "secret" : kind_fn == fn::kSlimeDoor ? "slime" : kind_fn == fn::kGate ? "gate" : "door";
                std::string pair;
                const auto centre_x = cell_x + float(owner.dx), centre_y = cell_y + float(owner.dy);
                for (const auto& other : owners) {
                    if (other.level == owner.level) continue;
                    const float near_x = std::max(float(other.dx) - centre_x, std::max(0.f, centre_x - float(other.dx + other.level->ds1.width())));
                    const float near_y = std::max(float(other.dy) - centre_y, std::max(0.f, centre_y - float(other.dy + other.level->ds1.height())));
                    if (std::max(near_x, near_y) <= 3.f) pair += std::format("{}{}", pair.empty() ? "" : ",", other.level->id);
                }
                const int mode_i = mode_index(mode);
                out += std::format("door\t{}\t{}\t{}\t{}\t{}\t{}\t{:.1f}\t{:.1f}\t{}\t{}\t{}x{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\n",
                                   level.id, current ? "self" : "near", npc_index, unit_index, object_class, kind, cell_x, cell_y,
                                   int(std::floor(centre_x * 5)), int(std::floor(centre_y * 5)), size_x, size_y,
                                   size_x > size_y ? "h" : size_y > size_x ? "v" : "sq", mode, built ? 1 : 0, room,
                                   room >= 0 && std::size_t(room) < up.size() && up[std::size_t(room)] ? 1 : 0, mode_i == 6 ? 1 : 0, hidden ? 1 : 0, pair.empty() ? "-" : pair);
            };
            std::vector<bool> made(level.units.size(), false);
            for (std::size_t n = 0; n < level.npcs.size(); ++n) {
                const auto& npc = level.npcs[n];
                if (npc.root != "objects" || !is_door_fn(npc.operate_fn)) continue;
                std::string_view mode = npc.mode;
                if (current && n < session.npc_states.size() && !session.npc_states[n].mode.empty()) mode = session.npc_states[n].mode;
                if (const auto used = session.world.doors.find({ &level, int(n) }); used != session.world.doors.end()) mode = d2d::game::kObjectModes[std::size_t(used->second.mode)];
                // the preset unit this object came from: the nearest object unit of its class
                int unit_index = -1;
                for (std::size_t i = 0; i < level.units.size(); ++i) {
                    const auto& unit = level.units[i];
                    if (unit.type != d2d::rules::unit_type::kObject || unit.id != npc.object_id) continue;
                    if (std::abs((float(unit.x) + 0.5f) / 5 - npc.x) < 1.f && std::abs((float(unit.y) + 0.5f) / 5 - npc.y) < 1.f) { unit_index = int(i); made[i] = true; break; }
                }
                emit(int(n), unit_index, npc.object_id, npc.operate_fn, npc.x, npc.y, npc.size_x, npc.size_y, mode, true,
                     npc.room, current && n < session.npc_states.size() && session.npc_states[n].hidden);
            }
            for (std::size_t i = 0; i < level.units.size() && builder; ++i) {
                const auto& unit = level.units[i];
                if (made[i] || unit.type != d2d::rules::unit_type::kObject || unit.id <= 0 || unit.id > 0x23d) continue;
                if (unit.x < 0 || unit.y < 0 || unit.x >= level.ds1.width() * 5 || unit.y >= level.ds1.height() * 5) continue;
                const auto row = builder->obj_row.find(std::to_string(unit.id));
                if (row == builder->obj_row.end()) continue;
                const int operate = std::atoi(std::string(builder->objects.get(row->second, "OperateFn")).c_str());
                if (!is_door_fn(operate) && std::atoi(std::string(builder->objects.get(row->second, "IsDoor")).c_str()) == 0) continue;
                emit(-1, int(i), unit.id, operate, (float(unit.x) + 0.5f) / 5, (float(unit.y) + 0.5f) / 5,
                     std::atoi(std::string(builder->objects.get(row->second, "SizeX")).c_str()), std::atoi(std::string(builder->objects.get(row->second, "SizeY")).c_str()),
                     "unbuilt", false, i < level.unit_rooms.size() ? level.unit_rooms[i] : -1, false);
            }
            counts += std::format("{}{}:{}", counts.empty() ? "" : ",", level.id, owned);
        }
        return out + std::format("ok doors={} total={} truncated={} owners={}\n", rows, total, total > rows ? 1 : 0, counts.empty() ? "-" : counts);
    });
    add("enter", [this](const Args& args) -> Reply {   // stand by warp i as if clicked: the next frame takes it
        if (args.size() < 3 || !session.level) return std::nullopt;
        const auto npc_index = std::size_t(std::atoi(args[2].c_str()));
        if (npc_index >= session.level->warps.size()) return std::string("err no such warp\n");
        std::tie(session.player.x, session.player.y) = session.level->nearest_free(session.level->warps[npc_index].x + 0.5f, session.level->warps[npc_index].y + 1.5f);
        session.target_x = session.player.x; session.target_y = session.player.y;
        session.player.walking = false;
        session.hero.take_warp = int(npc_index);
        return std::string("ok\n");
    });
    add("goto", [this](const Args& args) -> Reply {   // arrive on level id, at a free spot by its middle (quest tests); [player]: that one (a host's joiner)
        if (args.size() < 3 || !session.world.game_data) return std::nullopt;
        const auto* destination = session.world.game_data->level(std::atoi(args[2].c_str()));
        if (!destination || destination->ds1.width() == 0) return std::string("err no such level\n");
        const auto [spot_x, spot_y] = destination->nearest_free(float(destination->ds1.width()) / 2, float(destination->ds1.height()) / 2);
        auto& world = session.world;
        const auto who = args.size() >= 4 ? std::ranges::find_if(world.players, [&](const auto& player) { return player->character.name == args[3]; }) : world.players.begin();
        if (who == world.players.end()) return std::string("err no such player\n");
        world.act_as(**who);
        world.arrive(destination, spot_x, spot_y, "debug goto");
        world.act_as(world.lead());
        return std::format("ok {:.1f} {:.1f}\n", spot_x, spot_y);
    });
    add("grid", [this](const Args& args) -> Reply {   // the level, n spots a cell (subtiles: 5): '#' where a unit can't stand, a row a line
        if (!session.level) return std::nullopt;
        const int per_cell = args.size() >= 3 ? std::clamp(std::atoi(args[2].c_str()), 1, 5) : 1;
        const float step = 1.f / float(per_cell);
        // `grid <n> raw`: the terrain itself, '#' where the subtile at the spot is blocked (the walk grid's 0x0c09 bits, no
        // plus pattern); the default grid is where a unit can STAND, which is the plus (the subtile and its four
        // neighbours free) and so takes a subtile off each side of a path: a corridor 5 subtiles wide shows 3, and two
        // floors that touch at a corner show as separate only in the 4-connected reading (a unit still walks the corner).
        const bool raw = args.size() >= 4 && args[3] == "raw";
        std::string out;
        for (int y = 0; y < session.level->ds1.height() * per_cell; ++y) {
            for (int x = 0; x < session.level->ds1.width() * per_cell; ++x) {
                const float at_x = (float(x) + 0.5f) * step, at_y = (float(y) + 0.5f) * step;
                out += (raw ? session.level->blocked(at_x, at_y, 0x0c09) : session.level->unit_blocked(at_x, at_y)) ? '#' : '.';
            }
            out += '\n';
        }
        return out + "ok\n";
    });
    add("laid", [this](const Args& /*args*/) -> Reply {   // the order relevel laid the level's rooms in: `<list index> <x> <y>` per room, the first `up` were up
        if (!session.level) return std::nullopt;
        const auto& level = *session.level;
        const std::size_t count = level.rooms.size();
        std::string out = std::format("up {}\n", level.laid_up);
        for (std::size_t step = 0; step < count; ++step) {
            const std::size_t list_index = level.laid.empty() ? step : level.laid[step];
            const auto& room = level.rooms[count - 1 - list_index];   // the list is newest first
            out += std::format("{} {} {}\n", list_index, room.x, room.y);
        }
        return out + "ok\n";
    });
    add("level", [this](const Args& /*args*/) -> Reply {   // where the player is
        if (!session.level) return std::nullopt;
        return std::format("ok {} {:.2f} {:.2f} {} {} {} {}\n", session.level->id, session.player.x, session.player.y,
                           session.level->ds1.width(), session.level->ds1.height(), session.level->world_x, session.level->world_y);
    });
    // `debug levelmap`: the current level's rooms and objects as one JSON line (K1, read-only, no state is touched).
    // Units: level cells (a cell is 5 subtiles, the unit `debug level` and `debug presets` use). Only what the engine
    // already generated for the current level. `objects` is every objects-root unit `debug presets` lists (same walk).
    add("levelmap", [this](const Args& /*args*/) -> Reply {
        if (!session.level) return std::nullopt;
        const auto& level = *session.level;
        const auto esc = [](const std::string& text) {
            std::string out;
            for (const char c : text) { if (c == '"' || c == '\\') out += '\\'; if (static_cast<unsigned char>(c) >= 0x20) out += c; }
            return out;
        };
        std::string out = std::format("{{\"level\":{},\"unit\":\"cell\",\"width\":{},\"height\":{},\"rooms\":[", level.id, level.ds1.width(), level.ds1.height());
        for (std::size_t i = 0; i < level.rooms.size(); ++i) {
            const auto& room = level.rooms[i];
            out += std::format("{}{{\"x\":{},\"y\":{},\"w\":{},\"h\":{},\"preset\":{},\"def\":{}}}", i ? "," : "", room.x, room.y, room.width, room.height, room.kind == 2 ? "true" : "false", room.kind == 2 ? room.def : -1);
        }
        out += "],\"objects\":[";
        bool first = true;
        for (std::size_t i = 0; i < level.npcs.size(); ++i) {
            const auto& npc = level.npcs[i];
            if (npc.root != "objects" || (npc.object_id == 0 && npc.name.empty())) continue;
            namespace fn = d2d::rules::operate_fn;
            const char* kind = npc.operate_fn == fn::kShrine ? "shrine" : npc.operate_fn == fn::kChest ? "chest" : npc.operate_fn == fn::kInifussTree ? "tree"
                : npc.operate_fn == fn::kCairnStone ? "stone" : npc.operate_fn == fn::kGibbet ? "cage" : npc.operate_fn == fn::kWaypoint ? "waypoint"
                : npc.operate_fn == fn::kSanctuaryPortal ? "portal" : npc.operate_fn == fn::kDoor ? "door" : "object";
            const bool hidden = i < session.npc_states.size() && session.npc_states[i].hidden;
            const std::string_view mode = i < session.npc_states.size() && !session.npc_states[i].mode.empty() ? std::string_view(session.npc_states[i].mode) : std::string_view(npc.mode);
            out += std::format("{}{{\"index\":{},\"class\":{},\"name\":\"{}\",\"x\":{:.1f},\"y\":{:.1f},\"kind\":\"{}\",\"state\":\"{}\",\"hidden\":{}}}",
                               first ? "" : ",", i, npc.object_id, esc(npc.name), npc.x, npc.y, kind, esc(std::string(mode)), hidden ? "true" : "false");
            first = false;
        }
        out += "],\"warps\":[";
        for (std::size_t i = 0; i < level.warps.size(); ++i)
            out += std::format("{}{{\"index\":{},\"x\":{:.1f},\"y\":{:.1f},\"to\":{}}}", i ? "," : "", i, level.warps[i].x, level.warps[i].y, level.warps[i].destination);
        out += "],\"portals\":[";
        first = true;
        for (std::size_t i = 0; i < session.world.portal.size(); ++i)
            if (const auto& open = session.world.portal[i]; open.level) { out += std::format("{}{{\"which\":{},\"level\":{},\"x\":{:.1f},\"y\":{:.1f}}}", first ? "" : ",", i, open.level->id, open.x, open.y); first = false; }
        return out + "]}\nok\n";
    });
    // `debug levelmonsters`: the monsters of the current level, one JSON line (K1, read-only, no state is touched).
    // `presets` is every monster-type preset unit of the level's DS1 rooms (a superunique's spawn point is one: the Countess's
    // is a preset unit of the Tower Cellar 5 room, `kind` superunique, `super` its SuperUniques row); they exist from the
    // level's build, in level cells (subtile + 0.5, / 5, as the objects), `up` whether its room has come into play.
    // `monsters` is what is made so far: the rooms populate as the player nears them (Fight::rooms_up), so a monster
    // of a room not up is NOT there yet; its preset above is the read. `rooms_up` lists the room indices in play.
    add("levelmonsters", [this](const Args& /*args*/) -> Reply {
        if (!session.level || !session.world.game_data || !scene) return std::nullopt;
        const auto& level = *session.level;
        const auto& game_data = *session.world.game_data;
        const auto esc = [](const std::string& text) {
            std::string out;
            for (const char c : text) { if (c == '"' || c == '\\') out += '\\'; if (static_cast<unsigned char>(c) >= 0x20) out += c; }
            return out;
        };
        const auto& spawning = session.world.fight.spawning;
        const auto state = spawning.levels.find(&level);
        std::vector<bool> up(level.rooms.size(), false);
        std::string rooms_up;
        if (state != spawning.levels.end())
            for (const auto came_up : state->second.order)
                if (came_up < up.size() && !up[came_up]) { up[came_up] = true; rooms_up += std::format("{}{}", rooms_up.empty() ? "" : ",", came_up); }
        const int nmon = int(game_data.mon_bin.size()), nsu = int(game_data.superuniques.size());
        std::string out = std::format("{{\"level\":{},\"unit\":\"cell\",\"rooms_up\":[{}],\"presets\":[", level.id, rooms_up);
        bool first = true;
        for (std::size_t i = 0; i < level.units.size(); ++i) {
            const auto& unit = level.units[i];
            if (unit.type != d2d::rules::unit_type::kMonster) continue;
            const int room = i < level.unit_rooms.size() ? level.unit_rooms[i] : -1;
            const char* kind = unit.id >= nmon + nsu ? "place" : unit.id >= nmon ? "superunique" : "monster";
            const int super = unit.id >= nmon && unit.id < nmon + nsu ? unit.id - nmon : -1;
            std::string name;
            if (super >= 0) name = game_data.superuniques[std::size_t(super)].name;
            else if (unit.id >= 0 && unit.id < nmon && std::size_t(game_data.mon_bin[std::size_t(unit.id)]) < scene->monsters.types.size()) name = scene->monsters.types[std::size_t(game_data.mon_bin[std::size_t(unit.id)])].id;
            out += std::format("{}{{\"index\":{},\"kind\":\"{}\",\"id\":{},\"super\":{},\"name\":\"{}\",\"x\":{:.1f},\"y\":{:.1f},\"room\":{},\"up\":{}}}",
                               first ? "" : ",", i, kind, unit.id, super, esc(name), (float(unit.x) + 0.5f) / 5, (float(unit.y) + 0.5f) / 5, room,
                               room >= 0 && std::size_t(room) < up.size() && up[std::size_t(room)] ? "true" : "false");
            first = false;
        }
        out += "],\"monsters\":[";
        first = true;
        static constexpr std::array<const char*, 5> kBoss = { "none", "champion", "unique", "superunique", "minion" };
        for (const auto& monster : session.world.fight.monsters) {
            if (monster.gone || std::size_t(monster.type) >= scene->monsters.types.size()) continue;
            out += std::format("{}{{\"id\":{},\"type\":{},\"name\":\"{}\",\"display\":\"{}\",\"x\":{:.1f},\"y\":{:.1f},\"boss\":\"{}\",\"super\":{},\"mode\":\"{}\",\"life\":{},\"alive\":{}}}",
                               first ? "" : ",", monster.id, monster.type, esc(scene->monsters.types[std::size_t(monster.type)].id), esc(monster.npc.name), monster.unit.x, monster.unit.y,
                               kBoss[std::size_t(monster.boss)], monster.super, esc(std::string(monster.mode)), monster.hit_points, monster.alive() ? "true" : "false");
            first = false;
        }
        // `objpresets`: every object-type preset unit of the level's DS1 rooms, from the level's build like `presets` above and
        // not only the rooms already laid (a waypoint, a quest object, a chest of a room the player has not neared). Cells as
        // `debug levelmap`; `class` the DS1 object id (objects.txt Id when <= 573; above that a random shrine / chest the
        // room's seed picks), `name` objects.txt Name, `kind` as levelmap's, `room` the room index, `built` whether the room's
        // object is made (then `npc` is its levelmap index, else -1). Read-only; the objects.txt row reads are const.
        out += "],\"objpresets\":[";
        first = true;
        const auto builder = game_data.builder;
        for (std::size_t i = 0; i < level.units.size(); ++i) {
            const auto& unit = level.units[i];
            if (unit.type != d2d::rules::unit_type::kObject) continue;
            // A unit of a room laid off the level's grid (an edge room's overhang, a stale offset) is not in the level: none listed.
            if (unit.x < 0 || unit.y < 0 || unit.x >= level.ds1.width() * 5 || unit.y >= level.ds1.height() * 5) continue;
            std::string name;
            int operate = 0;
            if (builder && unit.id > 0 && unit.id <= 0x23d)
                if (const auto row = builder->obj_row.find(std::to_string(unit.id)); row != builder->obj_row.end()) {
                    name = std::string(builder->objects.get(row->second, "Name"));
                    operate = std::atoi(std::string(builder->objects.get(row->second, "OperateFn")).c_str());
                }
            namespace fn = d2d::rules::operate_fn;
            const char* kind = operate == fn::kShrine ? "shrine" : operate == fn::kChest ? "chest" : operate == fn::kInifussTree ? "tree"
                : operate == fn::kCairnStone ? "stone" : operate == fn::kGibbet ? "cage" : operate == fn::kWaypoint ? "waypoint"
                : operate == fn::kSanctuaryPortal ? "portal" : operate == fn::kDoor ? "door" : "object";
            const float cell_x = (float(unit.x) + 0.5f) / 5, cell_y = (float(unit.y) + 0.5f) / 5;
            int built = -1;
            for (std::size_t n = 0; n < level.npcs.size() && built < 0; ++n) {
                const auto& npc = level.npcs[n];
                if (npc.root == "objects" && npc.object_id == unit.id && std::abs(npc.x - cell_x) < 1.f && std::abs(npc.y - cell_y) < 1.f) built = int(n);
            }
            const int room = i < level.unit_rooms.size() ? level.unit_rooms[i] : -1;
            out += std::format("{}{{\"index\":{},\"class\":{},\"name\":\"{}\",\"kind\":\"{}\",\"x\":{:.1f},\"y\":{:.1f},\"room\":{},\"built\":{},\"npc\":{}}}",
                               first ? "" : ",", i, unit.id, esc(name), kind, cell_x, cell_y, room, built >= 0 ? "true" : "false", built);
            first = false;
        }
        return out + "]}\nok\n";
    });
    add("light", [this](const Args& args) -> Reply {   // the light grid round the player, a level (0..31) a subtile
        const std::pair<float, float> hero_at{ session.player.x, session.player.y };   // the player's light where they stand, as the frame's
        const auto light = frame_light(*session.scene, session.view, session.cam_x, session.cam_y, {}, -1, {}, nullptr, session.now_ms, &hero_at);   // the frame's clock: frame_light's eases keep it
        std::string out;
        for (int y = 0; y < light.grid.grid_size; ++y) {
            for (int x = 0; x < light.grid.grid_size; ++x) out += "0123456789abcdefghijklmnopqrstuv"[light.grid.values[std::size_t(y * light.grid.grid_size + x)] >> 3];
            out += '\n';
        }
        if (args.size() >= 3 && args[2] == "more") {   // `debug light more`: the lights stamped and the subtiles walls block
            for (const auto& stamp : light.stamps) out += std::format("light {} {} r8 {} {}\n", stamp.x, stamp.y, stamp.radius8, stamp.shadowed ? "shadowed" : "plain");
            for (int y = 0; y < light.grid.grid_size; ++y) {
                for (int x = 0; x < light.grid.grid_size; ++x) out += light.grid.blocked[std::size_t(y * light.grid.grid_size + x)] ? '#' : '.';
                out += '\n';
            }
        }
        return out + "ok " + std::to_string(light.grid.origin_x) + " " + std::to_string(light.grid.origin_y) + " bonus=" + std::to_string(session.view.light_bonus) + "\n";
    });
    add("objects", [this](const Args& /*args*/) -> Reply {   // operable objects: index, cell, kind (shrine, chest, opN), shrine row / trap, mode
        if (!session.level) return std::nullopt;
        std::string out;
        for (std::size_t i = 0; i < session.level->npcs.size(); ++i)
            if (const auto& npc = session.level->npcs[i]; npc.operate_fn > 0 && npc.root == "objects")
                out += std::format("{}\t{:.1f}\t{:.1f}\t{}\t{}\t{}\t{}\n", i, npc.x, npc.y, npc.operate_fn == d2d::rules::operate_fn::kShrine ? "shrine" : npc.operate_fn == d2d::rules::operate_fn::kChest ? "chest" : std::format("op{}", npc.operate_fn),
                                   npc.operate_fn == d2d::rules::operate_fn::kShrine ? npc.shrine : npc.operate_fn == d2d::rules::operate_fn::kChest ? npc.trap : npc.object_id, npc.locked ? "locked" : "-",
                                   i < session.npc_states.size() && !session.npc_states[i].mode.empty() ? session.npc_states[i].mode : std::string_view(npc.mode));
        return out + "ok\n";
    });
    // `object add <class> [x y]` / `object state <index> <mode> [hidden|shown]` (--lab-verbs, writers): put an objects.txt class on the
    // level in its default state (World's add_object, as a quest does for the last portal) beside the player or at the cell, and set its
    // mode; the player then operates it with `cmd interact <index>` as in play (stands, chests, levers). Added for the step proving
    // grounds (the Malus stand, object 108, ...). Reply `ok index=<i> class=<c> x y operate_fn mode name`.
    add("object", [this](const Args& args) -> Reply {
        if (args.size() < 4 || !session.level || !session.world.game_data || !session.world.game_data->builder) return std::nullopt;
        auto& level = const_cast<d2d::game::Level&>(*session.level);
        const auto describe = [&](std::size_t i) {
            const auto& npc = level.npcs[i];
            const std::string_view mode = i < session.npc_states.size() && !session.npc_states[i].mode.empty() ? session.npc_states[i].mode : std::string_view(npc.mode);
            return std::format("ok index={} class={} x={:.1f} y={:.1f} operate_fn={} mode={} hidden={} name={}\n", i, npc.object_id, npc.x, npc.y, npc.operate_fn, mode,
                               i < session.npc_states.size() && session.npc_states[i].hidden ? 1 : 0, npc.name);
        };
        if (args[2] == "add") {
            const int object_class = std::atoi(args[3].c_str());
            if (object_class <= 0) return std::string("err object add <objects.txt class> [x y]\n");
            float at_x = session.hero.player.x + 1.5f, at_y = session.hero.player.y;
            if (args.size() >= 6) { at_x = std::strtof(args[4].c_str(), nullptr); at_y = std::strtof(args[5].c_str(), nullptr); }
            const auto [spot_x, spot_y] = level.nearest_free(at_x, at_y);
            auto& builder = *session.world.game_data->builder;
            auto rgn = d2d::rules::Rng{ session.world.fight.rng.next() };
            const auto before = level.npcs.size();
            d2d::game::add_object(*session.world.game_data, builder.objects, builder.obj_row, level, object_class, int(std::floor(spot_x * 5)), int(std::floor(spot_y * 5)), rgn);
            if (level.npcs.size() == before) return std::string("err no such object class (objects.txt Id with a Token)\n");
            session.npc_states.resize(before);
            const auto fresh = d2d::game::npc_start(level);
            session.npc_states.insert(session.npc_states.end(), fresh.begin() + std::ptrdiff_t(before), fresh.end());
            d2d::game::stamp_footprint(level, level.npcs.back());
            return describe(before);
        }
        if (args[2] == "state" && args.size() >= 5) {
            const std::size_t index = std::size_t(std::atoi(args[3].c_str()));
            static constexpr std::string_view kModes[] = { "NU", "OP", "ON", "S1", "S2", "S3", "S4", "S5" };
            const auto mode = std::ranges::find(kModes, args[4]);
            if (index >= level.npcs.size() || level.npcs[index].root != "objects" || index >= session.npc_states.size()) return std::string("err no such object\n");
            if (mode == std::end(kModes)) return std::string("err mode NU|OP|ON|S1..S5\n");
            auto& npc = level.npcs[index];
            auto& state = session.npc_states[index];
            d2d::game::set_footprint(level, npc, false);
            state.mode = *mode;
            npc.mode = std::string(*mode);
            d2d::game::set_footprint(level, npc, npc.collision >> d2d::game::mode_index(*mode) & 1);
            for (std::size_t next = 5; next < args.size(); ++next) {
                if (args[next] == "hidden") state.hidden = true;
                else if (args[next] == "shown") state.hidden = false;
                else return std::string("err unknown token ") + args[next] + "\n";
            }
            return describe(index);
        }
        return std::nullopt;
    });
    // `objectlist`: EVERY object row of the level incl. hidden and non-operable ones (the plain `objects` lists the operable only):
    // `<index>\t<class (objects.txt id)>\t<x>\t<y>\t<operate_fn>\t<mode>\t<hidden 0|1>\t<locked 0|1>\t<name>`; then preset rooms not laid yet as `room\t<def>\t<x>\t<y>`.
    // Added for the Maggot Lair 3 shaft chest (class 356, operate_fn 41) of the quest drill matrix note 28.
    // `debug pads`: every teleport pad (OperateFn 27) the level has up, with the pad it takes the player to and the spot he
    // lands on (the free spot nearest the target pad, as World::operate): `index class x y room target target_x target_y
    // land_x land_y`, tab separated, target -1 when the rule finds none (teleport_pad_target, the one World::operate uses).
    // Only the rooms up so far hold pads (`debug objectlist` lists the same set).
    add("pads", [this](const Args& /*args*/) -> Reply {
        if (!session.level || !session.world.game_data) return std::nullopt;
        const auto& level = *session.level;
        std::string out;
        for (std::size_t i = 0; i < level.npcs.size(); ++i) {
            const auto& pad = level.npcs[i];
            if (pad.root != "objects" || pad.operate_fn != d2d::rules::operate_fn::kTeleportPad) continue;
            const int target = d2d::game::teleport_pad_target(*session.world.game_data, level, int(i));
            if (target < 0) { out += std::format("{}\t{}\t{:.1f}\t{:.1f}\t{}\t-1\t-1\t-1\t-1\t-1\n", i, pad.object_id, pad.x, pad.y, pad.room); continue; }
            const auto& other = level.npcs[std::size_t(target)];
            const auto [land_x, land_y] = level.nearest_free(other.x, other.y);
            out += std::format("{}\t{}\t{:.1f}\t{:.1f}\t{}\t{}\t{:.1f}\t{:.1f}\t{:.2f}\t{:.2f}\n", i, pad.object_id, pad.x, pad.y, pad.room, target, other.x, other.y, land_x, land_y);
        }
        return out + "ok\n";
    });
    // `debug position`: where the hero is now, for stepped probes: `ok level=<id> x= y= sx= sy= walking= goal_x= goal_y= warp=`
    // (cells, then subtiles, the walk's goal, the warp index being walked to or -1).
    add("position", [this](const Args& /*args*/) -> Reply {
        if (!session.level) return std::nullopt;
        const auto& hero = session.hero;
        return std::format("ok level={} x={:.3f} y={:.3f} sx={} sy={} walking={} goal_x={:.3f} goal_y={:.3f} warp={}\n", session.level->id,
                           hero.player.x, hero.player.y, int(std::floor(hero.player.x * 5)), int(std::floor(hero.player.y * 5)),
                           hero.player.walking ? 1 : 0, session.target_x, session.target_y, hero.take_warp);
    });
    add("objectlist", [this](const Args& /*args*/) -> Reply {
        if (!session.level) return std::nullopt;
        std::string out;
        for (std::size_t i = 0; i < session.level->npcs.size(); ++i) {
            const auto& npc = session.level->npcs[i];
            if (npc.root != "objects") continue;
            const bool hidden = i < session.npc_states.size() && session.npc_states[i].hidden;
            const std::string_view mode = i < session.npc_states.size() && !session.npc_states[i].mode.empty() ? std::string_view(session.npc_states[i].mode) : std::string_view(npc.mode);
            out += std::format("{}\t{}\t{:.1f}\t{:.1f}\t{}\t{}\t{}\t{}\t{}\n", i, npc.object_id, npc.x, npc.y, npc.operate_fn, mode, hidden ? 1 : 0, npc.locked ? 1 : 0, npc.name);
        }
        for (const auto& room : session.level->rooms)
            if (room.kind == 2) out += std::format("room\t{}\t{}\t{}\n", room.def, room.x + room.width / 2, room.y + room.height / 2);
        return out + "ok\n";
    });
    add("operate", [this](const Args& args) -> Reply {   // operate shrine / chest i where it stands
        if (args.size() < 3 || !session.level) return std::nullopt;
        const int npc_index = std::atoi(args[2].c_str());
        if (npc_index < 0 || std::size_t(npc_index) >= session.level->npcs.size()) return std::string("err no such object\n");
        session.operate(npc_index, session.now_ms, args.size() >= 4 ? std::atoi(args[3].c_str()) : -1);
        return std::format("ok life={} mana={} boost={}\n", session.hero.character.stats.fixed(d2d::d2s::kLife), session.hero.character.stats.fixed(d2d::d2s::kMana), session.hero.boost.shrine);
    });
    add("portals", [this](const Args& /*args*/) -> Reply {   // the player's portals: which, level id, cell (none: not open)
        std::string out;
        for (std::size_t i = 0; i < session.world.portal.size(); ++i)
            if (const auto& open = session.world.portal[i]; open.level) out += std::format("{}\t{}\t{:.1f}\t{:.1f}\n", i, open.level->id, open.x, open.y);
        return out + "ok\n";
    });
    add("presets", [this](const Args& /*args*/) -> Reply {   // every object / NPC the level placed: index, objects.txt id, cell, hidden, name
        if (!session.level) return std::nullopt;
        std::string out;
        for (std::size_t i = 0; i < session.level->npcs.size(); ++i) {
            const auto& npc = session.level->npcs[i];
            if (npc.object_id == 0 && npc.name.empty()) continue;
            out += std::format("{}\t{}\t{:.1f}\t{:.1f}\t{}\t{}\n", i, npc.object_id, npc.x, npc.y, i < session.npc_states.size() && session.npc_states[i].hidden ? 1 : 0, npc.name);
        }
        for (const auto& room : session.level->rooms)                // preset rooms (not laid yet too): LvlPrest def, its middle
            if (room.kind == 2) out += std::format("room\t{}\t{}\t{}\n", room.def, room.x + room.width / 2, room.y + room.height / 2);
        return out + "ok\n";
    });
    add("rain", [this](const Args& args) -> Reply {   // the weather: `debug rain [state]` (0 clear .. 3 falling) starts that state next tick
        auto& rain = session.rain;
        if (args.size() >= 3) { rain.state = (std::atoi(args[2].c_str()) + 3) % 4; rain.left = 0; }
        std::string out = "ok state=" + std::to_string(rain.state) + " density=" + std::to_string(rain.density) + " drops=" + std::to_string(rain.drops.size())
                        + " splashes=" + std::to_string(rain.splashes.size()) + " bubbles=" + std::to_string(rain.bubbles.size()) + " wind=" + std::to_string(rain.wind)
                        + " lightning=" + std::to_string(rain.lightning) + " second=" + std::to_string(rain.second) + " flash=" + std::to_string(rain.flash)
                        + " strike_left=" + std::to_string(rain.strike_left) + " flashing=" + std::to_string(rain.flashing);
        if (!rain.bubbles.empty()) {
            const auto& bubble = rain.bubbles.front();
            out += " bubble=" + std::to_string(bubble.x) + "," + std::to_string(bubble.y) + "," + std::to_string(bubble.kind) + "," + std::to_string(bubble.frame);
        }
        return out + "\n";
    });
    add("relevel", [this](const Args& args) -> Reply {   // lay the level's tiles again, rooms up in this order: `debug relevel <x>,<y> ...` (room cells)
        if (args.size() < 3 || !session.level) return std::nullopt;
        auto& level = const_cast<d2d::game::Level&>(*session.level);
        std::vector<std::size_t> came_up;
        for (std::size_t arg = 2; arg < args.size(); ++arg) {
            const auto comma = args[arg].find(',');
            const int x = std::atoi(args[arg].c_str()), y = comma == std::string::npos ? -1 : std::atoi(args[arg].c_str() + comma + 1);
            for (std::size_t index = 0; index < level.rooms.size(); ++index)
                if (level.rooms[index].x == x && level.rooms[index].y == y) came_up.push_back(index);
        }
        level.laid.clear();
        d2d::game::relevel(level, came_up, session.world.game_data, &session.world.fight.spawning);   // the camp's rooms next door kept; `debug tiles server` shows it
        return std::format("ok {}\n", came_up.size());
    });
    // `debug rooms up`: every room of the level comes into play (its preset objects, NPCs and monsters made) with the player staying
    // where it stands. NPCs and objects exist only as their room is up (Fight::rooms_up -> player_moved), at arrival the near list only:
    // in Kurast Docktown 9 of 48 rooms, so `npcs` lists Hratli and Natalya but not Ormus, Meshif, Alkor, Asheara or Cain. The verb
    // runs the very call a walk makes for each room's middle (what a `debug warp` lattice did), then once for the player's own room.
    add("rooms", [this](const Args& args) -> Reply {
        if (args.size() < 3 || args[2] != "up" || !session.level || !session.world.game_data) return std::nullopt;
        if (session.net_game) return std::string("err state joined game: the rooms are the host's\n");
        const auto& level = *session.level;
        const auto npcs_before = level.npcs.size(), monsters_before = session.world.fight.monsters.size();
        const float home_x = session.player.x, home_y = session.player.y;
        for (const auto& room : level.rooms)
            session.world.fight.rooms_up(level, float(room.x) + float(room.width) / 2, float(room.y) + float(room.height) / 2, false);
        session.world.fight.rooms_up(level, home_x, home_y, false);
        return std::format("ok rooms={} npcs={}->{} monsters={}->{}\n", level.rooms.size(), npcs_before, level.npcs.size(),
                           monsters_before, session.world.fight.monsters.size());
    });
    add("tiles", [this](const Args& args) -> Reply {   // every picked tile: `x y wall|floor|shadow o<orientation> <dt1>:<index>` (whisper town's form, level cells)
        if (!session.level) return std::nullopt;
        const auto& level = *session.level;
        std::string out = std::format("level {}\n", level.id);
        auto name_of = [&](const d2d::dt1::Tile* tile) {
            for (const auto& [file, archive] : level.tile_dt1s.archive) {
                const auto tiles = archive->tiles();
                if (!tiles.empty() && tile >= tiles.data() && tile < tiles.data() + tiles.size()) return std::format("{}:{}", file->name, tile - tiles.data());
            }
            return std::string("?");
        };
        static constexpr std::array<const char*, 3> kKind = { "wall", "floor", "shadow" };
        const auto& picks = args.size() >= 3 && args[2] == "server" ? level.picks : level.shown();   // `debug tiles server`: collision's
        for (std::size_t cell = 0; cell < picks.size(); ++cell)
            for (const auto& pick : picks[cell])
                out += std::format("{} {} {} o{} {}\n", cell % level.ds1.width(), cell / level.ds1.width(), kKind[std::min<std::size_t>(pick.layer, 2)],
                                   int(pick.orient), name_of(pick.tile));
        return out + "ok\n";
    });
    add("tomb", [this](const Args& /*args*/) -> Reply {   // the true Tal Rasha's Tomb (the act seed's roll, FUN_0061aeb0)
        if (!session.world.game_data) return std::string("err no game data\n");
        auto act = d2d::drlg::act_seed(session.world.game_data->map_seed);
        return std::format("ok {}\n", d2d::drlg::roll_act2_tombs(act).boss);
    });
    add("walls", [this](const Args& args) -> Reply {   // a cell's wall tiles: `debug walls <x> <y>` -> layer:orientation ...
        if (args.size() < 4) return std::nullopt;
        const int x = std::atoi(args[2].c_str()), y = std::atoi(args[3].c_str());
        const auto& level = *session.level;
        std::string out = "ok";
        if (x >= 0 && y >= 0 && x < int(level.ds1.width()) && y < int(level.ds1.height())) {
            const auto off = std::size_t(y) * std::size_t(level.ds1.width()) + std::size_t(x);
            if (!level.picks.empty()) for (const auto& pick : level.picks[off]) out += std::format(" {}:{}", int(pick.layer), int(pick.orient));
            else for (const auto& layer : level.ds1.walls()) out += std::format(" w{}{}", layer.cells[off].wall_type, layer.cells[off].hidden ? "h" : "");
        }
        return out + "\n";
    });
    add("warp", [this](const Args& args) -> Reply {   // put the player at cell (x, y), or the nearest free spot
        if (args.size() < 4) return std::nullopt;
        session.player.x = session.target_x = std::strtof(args[2].c_str(), nullptr);
        session.player.y = session.target_y = std::strtof(args[3].c_str(), nullptr);
        const bool inside = session.level && session.player.x >= 0 && session.player.y >= 0 && session.player.x < float(session.level->ds1.width()) && session.player.y < float(session.level->ds1.height());
        if (inside) { std::tie(session.player.x, session.player.y) = session.level->nearest_free(session.player.x, session.player.y); session.target_x = session.player.x; session.target_y = session.player.y; }
        session.player.walking = false;
        session.hero.interact_npc = -1;
        return std::string("ok\n");
    });
    // The level's warps: index, cell, where to; then (d.idle fork) the tile unit's cell and a cell whose click lands
    // in the middle of LvlWarp's Select box, the rule World::warp_clicked takes a warp by (upstream 66aece1a). A
    // client that clicks a warp needs that point: the tile's own cell is outside the box for cave mouths.
    add("warps", [this](const Args& /*args*/) -> Reply {
        if (!session.level) return std::nullopt;
        std::string out;
        for (std::size_t i = 0; i < session.level->warps.size(); ++i) {
            const auto& warp = session.level->warps[i];
            // warp_clicked's pixel transform inverted at the box centre: x - y = (px + (ux - uy) * 16) / 80,
            // x + y = (py + (ux + uy) * 8) / 40, with ux, uy the unit's subtile.
            const int unit_x = int(std::floor(warp.unit_x * 5)), unit_y = int(std::floor(warp.unit_y * 5));
            const auto [select_x, select_y, select_dx, select_dy] = warp.select;
            const float diff = (float(select_x) + float(select_dx) / 2 + float((unit_x - unit_y) * 16)) / 80;
            const float sum = (float(select_y) + float(select_dy) / 2 + float((unit_x + unit_y) * 8)) / 40;
            // A client clicks subtile centres: report the centre nearest the box's middle whose click
            // warp_clicked accepts (the box spans several subtiles; -1 -1 when none within 3 does).
            const int mid_x = int(std::floor((sum + diff) / 2 * 5)), mid_y = int(std::floor((sum - diff) / 2 * 5));
            float click_x = -1, click_y = -1;
            for (int ring = 0; ring <= 3 && click_x < 0; ++ring)
                for (int dy = -ring; dy <= ring && click_x < 0; ++dy)
                    for (int dx = -ring; dx <= ring && click_x < 0; ++dx) {
                        if (std::max(std::abs(dx), std::abs(dy)) != ring) continue;
                        const float cx = (float(mid_x + dx) + 0.5f) / 5, cy = (float(mid_y + dy) + 0.5f) / 5;
                        if (d2d::game::World::warp_clicked(warp, cx, cy)) { click_x = cx; click_y = cy; }
                    }
            out += std::format("{}\t{:.1f}\t{:.1f}\t{}\t{:.2f}\t{:.2f}\t{:.2f}\t{:.2f}\n", i, warp.x, warp.y, warp.destination,
                               warp.unit_x, warp.unit_y, click_x, click_y);
        }
        return out + "ok\n";
    });
    // `debug warptriggers`: the TRIGGER AREAS of the level's warps, read-only (K1, ADR 0022 of the bot repo; nothing is touched).
    // A warp is taken by a CLICK inside its tile unit's LvlWarp Select box (World::warp_clicked), then the walk ends within
    // World::warp_close of the unit; stepping over the tile alone takes nothing. So a warp's trigger is two sets of subtile
    // cells, both asked of the engine's own predicates (no copy of the rule here): `click` the cells whose click takes the
    // warp, `reach` the cells from which a click on it is taken at once. A subtile (x, y) is tested at its centre
    // ((x + 0.5) / 5 cells), the point a client clicks. Sets are runs `[y, x0, x1]` (x0..x1 inclusive); the scan covers
    // the unit's subtile +-`scan`, `truncated` is true when a run touches the scan edge. `select` is LvlWarp's box,
    // `unit` the tile unit's subtile; `to` the destination level. One JSON line, then `ok`.
    add("warptriggers", [this](const Args& /*args*/) -> Reply {
        if (!session.level) return std::nullopt;
        constexpr int kScan = 40;
        std::string out = std::format("{{\"level\":{},\"unit\":\"subtile\",\"scan\":{},\"reach_rule\":{},\"warps\":[", session.level->id, kScan, d2d::rules::kWarpReach);
        for (std::size_t i = 0; i < session.level->warps.size(); ++i) {
            const auto& warp = session.level->warps[i];
            const int unit_x = int(std::floor(warp.unit_x * 5)), unit_y = int(std::floor(warp.unit_y * 5));
            const auto [select_x, select_y, select_dx, select_dy] = warp.select;
            bool truncated = false;
            const auto runs = [&](auto&& test) {
                std::string text;
                for (int y = unit_y - kScan; y <= unit_y + kScan; ++y) {
                    int start = INT_MIN;
                    for (int x = unit_x - kScan; x <= unit_x + kScan + 1; ++x) {
                        const bool inside = x <= unit_x + kScan && x >= 0 && y >= 0 && test((float(x) + 0.5f) / 5, (float(y) + 0.5f) / 5);
                        if (inside && start == INT_MIN) start = x;
                        if (!inside && start != INT_MIN) {
                            text += std::format("{}[{},{},{}]", text.empty() ? "" : ",", y, start, x - 1);
                            if (start == unit_x - kScan || x - 1 == unit_x + kScan || y == unit_y - kScan || y == unit_y + kScan) truncated = true;
                            start = INT_MIN;
                        }
                    }
                }
                return text;
            };
            const std::string click = runs([&](float x, float y) { return d2d::game::World::warp_clicked(warp, x, y); });
            const std::string reach = runs([&](float x, float y) { return d2d::game::World::warp_close(warp, x, y); });
            // `exact`: a cell point (floats) warp_clicked takes at the Select box's middle, for `cmd move x y`; null if none. A
            // 0 x 0 box (LvlWarp rows 19, 50, 60, 61, 64, 79, 80) has an empty `click` (no subtile centre lands on its one pixel).
            const auto exact = d2d::game::World::warp_click_point(warp);
            const std::string exact_text = exact ? std::format("[{:.6f},{:.6f}]", exact->first, exact->second) : "null";
            out += std::format("{}{{\"index\":{},\"to\":{},\"unit\":[{},{}],\"select\":[{},{},{},{}],\"click\":[{}],\"reach\":[{}],\"exact\":{},\"truncated\":{}}}",
                               i ? "," : "", i, warp.destination, unit_x, unit_y, select_x, select_y, select_dx, select_dy, click, reach, exact_text, truncated ? "true" : "false");
        }
        return out + "]}\nok\n";
    });
    add("wp", [this](const Args& args) -> Reply {   // activate waypoint index n, `all`, or `level <id>`; `list` reads the live bits (the waypoint of that Levels.txt id)
        if (args.size() < 3) return std::nullopt;
        if (args[2] == "all") {
            for (int index = 0; index < 39; ++index) session.world.set_waypoint(index);
            return std::string("ok 39\n");
        }
        if (args[2] == "list") {   // `wp list`: the LIVE waypoint bits (not the save's): `<index>\t<Levels.txt id or -1>\t<0|1>` for the active difficulty, then `ok mask=<d0>,<d1>,<d2> active=<d>` (bit i = waypoint index i)
            const auto& header = session.hero.character.header;
            const int diff = header.active_difficulty();
            std::string out;
            for (int index = 0; index < 39; ++index) {
                int level_id = -1;
                if (scene) for (const auto& act : scene->waypoint_levels) for (const auto& row : act) if (row.waypoint == index) level_id = row.level;
                out += std::format("{}\t{}\t{}\n", index, level_id, header.waypoint(diff, index) ? 1 : 0);
            }
            std::string masks;
            for (int d = 0; d < 3; ++d) {
                std::uint64_t mask = 0;
                for (int b = 0; b < 40; ++b) if (header.waypoint(d, b)) mask |= std::uint64_t(1) << b;
                masks += std::format("{}{}", d ? "," : "", mask);
            }
            return out + std::format("ok mask={} active={}\n", masks, diff);
        }
        if (args[2] == "level") {
            if (!scene) return std::string("err no scene\n");
            const int wanted = args.size() >= 4 ? std::atoi(args[3].c_str()) : -1;
            for (const auto& act : scene->waypoint_levels)
                for (const auto& row : act)
                    if (row.level == wanted) { session.world.set_waypoint(row.waypoint); return std::format("ok {}\n", row.waypoint); }
            return std::string("err no waypoint on that level\n");
        }
        session.world.set_waypoint(std::atoi(args[2].c_str()));
        return std::string("ok\n");
    });
}

}  // namespace d2d::client
