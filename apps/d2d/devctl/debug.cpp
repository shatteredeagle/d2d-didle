// SPDX-License-Identifier: GPL-3.0-or-later
// The `debug` verb's table: debug.hpp.
#include "debug.hpp"

#include "scene.hpp"
#include "session.hpp"
#include "ui.hpp"

#include <atomic>
#include <cassert>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace d2d::client {

DebugVerbs::DebugVerbs(CharCreateUI& character_ui, ClientSession& in_game, std::optional<Scene>& loaded_scene)
    : character(character_ui), session(in_game), scene(loaded_scene) {
    add_combat();
    add_fight();
    add_hero();
    add_lab();
    add_missiles();
    add_skills();
    add_level();
    add_net();
}

void DebugVerbs::add(const std::string& name, Verb verb) {
    [[maybe_unused]] const bool added = verbs_.emplace(name, std::move(verb)).second;
    assert(added && "a debug sub-verb added twice");
}

namespace {
std::atomic<bool> g_lab_verbs{false};
std::atomic<bool> g_item_verbs{false};
std::atomic<bool> g_vault_verbs{false};
std::atomic<bool> g_read_combat{false};
std::atomic<bool> g_vault_pay{false};
std::atomic<bool> g_measured_run{false};
}

void DebugVerbs::set_lab_verbs(bool on) { g_lab_verbs = on; }
bool DebugVerbs::lab_verbs() { return g_lab_verbs; }
void DebugVerbs::set_item_verbs(bool on) { g_item_verbs = on; }
bool DebugVerbs::item_verbs() { return g_item_verbs || g_lab_verbs; }
void DebugVerbs::set_vault_verbs(bool on) { g_vault_verbs = on; }
bool DebugVerbs::vault_verbs() { return g_vault_verbs; }
void DebugVerbs::set_vault_pay(bool on) { g_vault_pay = on; }
bool DebugVerbs::vault_pay() { return g_vault_pay; }
void DebugVerbs::set_measured_run(bool on) { g_measured_run = on; }
bool DebugVerbs::measured_run() { return g_measured_run; }
void DebugVerbs::set_read_combat(bool on) { g_read_combat = on; }
bool DebugVerbs::read_combat() { return g_read_combat || g_lab_verbs; }

// Allow-list, not deny-list: a sub-verb added later is gated until someone lists it here.
bool DebugVerbs::read_only(const Args& args) {
    if (args.size() < 2) return true;   // bare `debug`: the usage line
    static constexpr std::string_view kRead[] = {
        "players", "level", "warps", "warptriggers", "portals", "presets", "objects", "levelmap", "levelmonsters", "corpses", "layout", "nearby", "grid", "blocked",
        "attack", "passives", "itemat", "missiles", "help", "tomb", "unbuilt", "pets", "critters", "net", "roster",
        "laid", "light", "walls", "tiles", "objectlist", "pads", "position", "doors",
    };
    const std::string& sub = args[1];
    for (const auto name : kRead) if (sub == name) return true;
    if (sub == "minions" || sub == "skillstate" || sub == "combatlog") return true;   // gated by --read-combat in run()
    if (sub == "states") return args.size() == 2;                                  // `states set|clear` write
    if (sub == "quest") return (args.size() >= 3 && (args[2] == "list" || args[2] == "words")) || (args.size() >= 4 && args[3] == "show");
    if (sub == "wp") return args.size() >= 3 && args[2] == "list";                 // `wp <n>|all|level` write
    return false;
}

std::string DebugVerbs::run(const Args& args) const {
    if (args.size() >= 2 && (args[1] == "minions" || args[1] == "skillstate" || args[1] == "combatlog") && !read_combat())
        return "err read combat off: debug " + args[1] + " needs d2d --read-combat\n";
    if (args.size() >= 2 && (args[1] == "paygold" || args[1] == "creditgold")) {   // its own flag: --lab-verbs alone never pays or credits
        if (!vault_pay()) return "err vault pay off: debug " + args[1] + " needs d2d --vault-pay\n";
    } else if (!lab_verbs() && !read_only(args)) return "err lab verbs off: debug " + args[1] + " needs d2d --lab-verbs\n";
    if (args.size() >= 2) {
        if (const auto verb = verbs_.find(args[1]); verb != verbs_.end()) {
            if (auto reply = verb->second(args)) return *std::move(reply);
        }
    }
    return "err debug wp <index|all|level <id>|list>|objectlist|collision|automap|portals|objects|net|statpts <n>|skillpts <n>|wear|unid|level|blocked <x> <y>|warp <x> <y>|act <1-5>|help|hit <dmg>|merc hire <type> [level]|level <n>|heal|kill|revive|hurt <dmg>|pin on|off|cast <skill> <x> <y>|unit <id>|near|mana full|mon set <id> life|frac|maxlife|dmg|res ...|states set|clear <skill>|spawn <monster> [n] [champion|unique]|quest list|words|set|bit|join|durability <slot|all> <v>|belt clear|unequip <slot|belt>|give <code> pack|belt|stat <id> <v>|quest <q>|skill left|right <id>|points <id> <n>\n";
}

}  // namespace d2d::client
