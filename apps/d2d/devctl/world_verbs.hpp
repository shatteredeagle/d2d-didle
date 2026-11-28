// SPDX-License-Identifier: GPL-3.0-or-later
// Input verbs, second set (Q13, ADR 0021 of the bot repo): buy, sell, waypoint, portal, pickup. Each is the client's own
// message (C->S 0x32 buy, 0x33 sell, 0x49 waypoint, 0x13 interact with a town portal, 0x16 pickup) sent through
// ClientSession::send exactly as the pointer handlers send it; the World's handlers do the work (World::deal, the cmd::Waypoint
// and cmd::Interact branches of commands.cpp, the pickup walk of tick.cpp). Nothing is written here: a refusal names its
// cause BEFORE the message is sent (the handlers drop a bad request silently, a client UI never offers one), and the
// check is the handler's own rule function run on a copy (rules::store_buy, rules::store_sell, rules::sellable,
// Header::waypoint). Ordinary input, no flag: `caps` lists input.buy, input.sell, input.waypoint, input.portal,
// input.pickup. Reply: one JSON line, then `ok`; a refusal is `err <code> <why>`.
#pragma once

#include "debug.hpp"
#include "session.hpp"

#include <cmath>
#include <format>
#include <string>
#include <vector>

namespace d2d::client::world_verbs {

inline std::string refuse(const std::string& code, const std::string& why) { return "err " + code + " " + why + "\n"; }
inline std::string reply(const std::string& json) { return json + "\nok\n"; }
inline std::string json_text(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) { if (c == '"' || c == '\\') out += '\\'; out += c; }
    return out + "\"";
}

// The common preconditions: a single-player game with a live hero (a joined game's world is the host's).
inline std::string precheck(ClientSession& session, bool needs_scene, const std::optional<Scene>& scene) {
    if ((needs_scene && !scene) || !session.world.actor || !session.world.level || !session.world.game_data) return refuse("game", "not in a game");
    if (session.net_game) return refuse("joined", "a joined game: the host's world answers, use the pointer path");
    if (session.world.fight.dead()) return refuse("dead", "the hero is dead");
    return {};
}

// buy <stock> [tab] [fill]: stock item `stock` of the open window's tab (default: the window's own tab); fill is a shift-click
// on a multibuy item. Refusals: closed (no vendor window), stock (no such index), gold (not enough), space (no room), refused.
inline std::string buy(ClientSession& session, const std::optional<Scene>& scene, const std::vector<std::string>& args) {
    if (const auto bad = precheck(session, true, scene); !bad.empty()) return bad;
    if (args.size() < 2) return refuse("usage", "buy <stock> [tab] [fill]");
    auto& actor = *session.world.actor;
    if (actor.store.npc < 0) return refuse("closed", "no vendor window is open (choose Trade in the NPC menu first)");
    const int stock = std::atoi(args[1].c_str());
    int tab = args.size() > 2 && args[2] != "fill" ? std::atoi(args[2].c_str()) : session.store.tab;
    const bool fill = args.back() == "fill";
    if (tab < 0 || tab > 3) tab = session.store.tab;
    auto store = actor.store;                         // the handler's own sequence, on copies
    store.reduced = session.world.reduced_prices();
    store.tab = tab;
    if (stock < 0 || std::size_t(stock) >= store.tabs[std::size_t(tab)].size()) return refuse("stock", "no such stock index on that tab");
    auto items = actor.character.items;
    auto stats = actor.character.stats;
    const auto& game_data = *session.world.game_data;
    const auto& belt = game_data.belts[std::size_t(d2d::game::belt_index(game_data, items))];
    const auto worn_by = d2d::game::wearer(game_data, actor.character.header.cls, items, stats);
    const auto stocked = store.tabs[std::size_t(tab)][std::size_t(stock)];
    const auto purse = [&](const d2d::d2s::Stats& s) { return s.get(d2d::d2s::kGold) + s.get(d2d::d2s::kGoldBank); };
    const auto before = purse(stats);
    const auto result = store.gamble ? d2d::rules::store_gamble(game_data.rules, store, stock, items, stats)
                                     : d2d::rules::store_buy(game_data.rules, store, stock, items, stats, belt.boxes, fill, &worn_by,
                                                             d2d::game::required_level(game_data, stocked, worn_by.cls));
    using d2d::rules::Trade;
    if (result == Trade::no_gold) return refuse("gold", "not enough gold for " + stocked.code);
    if (result == Trade::no_room) return refuse("space", "no room in the backpack for " + stocked.code);
    if (result != Trade::done) return refuse("refused", "the vendor refused the sale");
    if (stocked.id < 0) return refuse("refused", "the stock item has no unit id yet");   // upstream names the stock item by its unit id (C->S 0x32 +5)
    session.send(cmd::Buy{ stocked.id, fill });
    return reply(std::format("{{\"verb\":\"buy\",\"code\":{},\"stock\":{},\"tab\":{},\"price\":{},\"gold_after\":{}}}",
                             json_text(stocked.code), stock, tab, before - purse(stats), stats.get(d2d::d2s::kGold)));
}

// sell <item id>: a stored, worn (not with the hand full) or held item to the open window. Refusals: closed, item, cursor (a
// worn item with something in the hand), belt (a belt item), refused (the vendor does not buy it: flag 0x1000, quest item).
inline std::string sell(ClientSession& session, const std::optional<Scene>& scene, const std::vector<std::string>& args) {
    if (const auto bad = precheck(session, true, scene); !bad.empty()) return bad;
    if (args.size() < 2) return refuse("usage", "sell <item id>");
    auto& actor = *session.world.actor;
    if (actor.store.npc < 0) return refuse("closed", "no vendor window is open (choose Trade in the NPC menu first)");
    const int id = std::atoi(args[1].c_str());
    const d2d::d2s::Item* found = actor.held && actor.held->id == id ? &*actor.held : nullptr;
    if (!found) {
        const auto at = std::ranges::find(actor.character.items, id, &d2d::d2s::Item::id);
        if (at != actor.character.items.end()) found = &*at;
    }
    if (!found) return refuse("item", "no such item");
    const auto& tables = session.world.game_data->rules;
    if (!d2d::rules::sellable(tables, *found)) return refuse("refused", "the vendor does not buy " + found->code);
    if (found->location == d2d::d2s::item_location::kBelt) return refuse("belt", "a belt item cannot be sold from the belt");
    if (found->location == d2d::d2s::item_location::kEquipped && actor.held) return refuse("cursor", "the hand is not empty: put it down first");
    const auto price = d2d::rules::item_price(tables, *found, actor.store.npc_id, true, actor.store.header);
    const std::string code = found->code;
    session.send(cmd::Sell{ id });
    return reply(std::format("{{\"verb\":\"sell\",\"id\":{},\"code\":{},\"price\":{}}}", id, json_text(code), price));
}

// waypoint <level> [object]: from the OPEN waypoint panel to the waypoint of `level` (the panel closes, as a row click does).
// Refusals: closed (the panel is not open: walk to the waypoint first, `cmd interact <object>`), level (no waypoint there),
// here (that level), inactive (not yet touched on this difficulty).
inline std::string waypoint(ClientSession& session, const std::optional<Scene>& scene, const std::vector<std::string>& args) {
    if (const auto bad = precheck(session, true, scene); !bad.empty()) return bad;
    if (args.size() < 2) return refuse("usage", "waypoint <level> [object]");
    if (!session.waypoint.open) return refuse("closed", "the waypoint panel is not open (interact with the waypoint first)");
    const int level = std::atoi(args[1].c_str());
    const int object = args.size() > 2 ? std::atoi(args[2].c_str()) : session.waypoint.npc;
    const auto& world = session.world;
    if (std::size_t(object) >= world.level->npcs.size() || world.level->npcs[std::size_t(object)].operate_fn != d2d::rules::operate_fn::kWaypoint)
        return refuse("object", "that object is not a waypoint");
    const int index = d2d::game::waypoint_index(*world.game_data, level);
    if (index < 0) return refuse("level", "no waypoint in that level");
    if (level == world.level->id) return refuse("here", "already at that waypoint");
    const auto& header = world.actor->character.header;
    if (!header.waypoint(header.active_difficulty(), index)) return refuse("inactive", "that waypoint is not active yet");
    session.send(cmd::Waypoint{ object, level });
    session.waypoint = {};
    return reply(std::format("{{\"verb\":\"waypoint\",\"object\":{},\"level\":{},\"from\":{}}}", object, level, world.level->id));
}

// portal [which]: no argument lists the town portals here; `portal <which>` walks to portal `which` and takes it (the message
// a click on it sends: interact -2000 - which). Refusals: none (no such portal), elsewhere (it stands in another level).
inline std::string portal(ClientSession& session, const std::optional<Scene>& scene, const std::vector<std::string>& args) {
    if (const auto bad = precheck(session, true, scene); !bad.empty()) return bad;
    const auto& world = session.world;
    const auto& actor = *world.actor;
    if (args.size() < 2) {
        std::string list;
        for (std::size_t k = 0; k < world.portal.size(); ++k) {
            const auto& entry = world.portal[k];
            if (!entry.level) continue;
            list += std::format("{}{{\"which\":{},\"level\":{},\"x\":{:.1f},\"y\":{:.1f},\"here\":{}}}", list.empty() ? "" : ",", k, entry.level->id, entry.x, entry.y,
                                entry.level == world.level ? "true" : "false");
        }
        return reply("{\"verb\":\"portal\",\"portals\":[" + list + "]}");
    }
    const int which = std::atoi(args[1].c_str());
    if (which < 0 || std::size_t(which) >= world.portal.size() || !world.portal[std::size_t(which)].level) return refuse("none", "no such town portal");
    const auto& entry = world.portal[std::size_t(which)];
    if (entry.level != world.level) return refuse("elsewhere", "that portal stands in another level");
    session.send(cmd::Interact{ -2000 - which });
    return reply(std::format("{{\"verb\":\"portal\",\"which\":{},\"x\":{:.1f},\"y\":{:.1f},\"dist\":{:.1f}}}", which, entry.x, entry.y,
                             std::hypot(entry.x - actor.player.x, entry.y - actor.player.y)));
}

// pickup <ground id> [max cells]: walk to the item and take it (the engine's own walk; the hero need not be near). With a
// maximum, refuse `far` beyond it. Refusals: item (not on the floor), far. The reply carries the distance walked from.
inline std::string pickup(ClientSession& session, const std::optional<Scene>& scene, const std::vector<std::string>& args) {
    if (const auto bad = precheck(session, true, scene); !bad.empty()) return bad;
    if (args.size() < 2) return refuse("usage", "pickup <ground id> [max cells]");
    const auto& actor = *session.world.actor;
    const int id = std::atoi(args[1].c_str());
    const int at = session.world.loot.index_of(id);
    if (at < 0) return refuse("item", "no such item on the floor");
    const auto& ground = session.world.loot.ground[std::size_t(at)];
    const float dist = std::hypot(ground.x - actor.player.x, ground.y - actor.player.y);
    if (args.size() > 2 && dist > std::stof(args[2])) return refuse("far", std::format("{:.1f} cells away, beyond {}", dist, args[2]));
    session.send(cmd::Pickup{ id });
    return reply(std::format("{{\"verb\":\"pickup\",\"id\":{},\"code\":{},\"dist\":{:.1f}}}", id, json_text(ground.item.code), dist));
}

}  // namespace d2d::client::world_verbs
