// SPDX-License-Identifier: GPL-3.0-or-later
// The devctl `debug` verb (docs/control_channel.md): its sub-verbs, one
// handler each, kept by name. Each area adds its own in its own file, in
// name order (debug_fight.cpp, _hero, _level, _net), so two changes
// that each add a sub-verb don't touch the same lines.
#pragma once

#include "scene.hpp"
#include "session.hpp"
#include "ui.hpp"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace d2d::client {

class DebugVerbs {
public:
    using Args = std::vector<std::string>;
    // nullopt: the arguments don't fit the sub-verb (too few, or no level or
    // scene yet); the reply is then the usage line.
    using Reply = std::optional<std::string>;
    using Verb = std::function<Reply(const Args&)>;

    // The references are main()'s loop locals; the channel that holds this
    // is pumped only inside that loop.
    DebugVerbs(CharCreateUI& character_ui, ClientSession& in_game, std::optional<Scene>& loaded_scene);
    DebugVerbs(const DebugVerbs&) = delete;
    DebugVerbs& operator=(const DebugVerbs&) = delete;
    DebugVerbs(DebugVerbs&&) = delete;
    DebugVerbs& operator=(DebugVerbs&&) = delete;
    ~DebugVerbs() = default;

    // `debug <sub-verb> ...`: the sub-verb's reply, else the usage line. Without
    // --lab-verbs only the read-only sub-verbs (read_only) run; every other one
    // (the setup / cheat / lab verbs, and any added later) answers `err lab verbs off`.
    [[nodiscard]] std::string run(const Args& args) const;

    // `--lab-verbs` (default off). Set once in main() before the channel listens.
    static void set_lab_verbs(bool on);
    [[nodiscard]] static bool lab_verbs();
    // `--item-verbs` (default off): only the item verbs (caps, item, gold: components/game/item_verbs.hpp), none of the cheat verbs. --lab-verbs implies it.
    static void set_item_verbs(bool on);
    [[nodiscard]] static bool item_verbs();
    // `--vault-verbs` (default off, SPIKE): `ground full`, `item full`, `item create` (apps/d2d/devctl/vault_verbs.hpp). --lab-verbs does NOT imply it.
    static void set_vault_verbs(bool on);
    [[nodiscard]] static bool vault_verbs();
    // `--read-combat` (default off): the combat READ verbs `debug minions|skillstate|combatlog` and the journal behind the last one (reads, ADR 0022 and 0026 of the bot repo). --lab-verbs implies it.
    static void set_read_combat(bool on);
    [[nodiscard]] static bool read_combat();
    // `--vault-pay` (default off, d.idle fork only, not for upstream without the owner's approval): the one write the vault gold Reveal may do, `debug paygold <amount> <orderid>`
    // (ADR 0029 of the bot repo, amending ADR 0014). --lab-verbs does NOT imply it. Refused in a measured run (set_measured_run).
    static void set_vault_pay(bool on);
    [[nodiscard]] static bool vault_pay();
    // A measured run (--lockstep, or the environment names a run: D2BOT_RUN / D2D_MEASURED_RUN): `debug paygold` answers err.
    static void set_measured_run(bool on);
    [[nodiscard]] static bool measured_run();
    // Whether `debug <args...>` only reads (the allow-list the gate leaves open).
    [[nodiscard]] static bool read_only(const Args& args);

private:
    void add(const std::string& name, Verb verb);
    void add_combat();     // the lab patch set: the read verbs minions, skillstate, combatlog (--read-combat)
    void add_fight();
    void add_hero();
    void add_lab();   // the lab patch set: the sub-verbs only the d.idle fork has
    void add_missiles();   // the lab patch set: debug missiles
    void add_skills();     // the lab patch set: debug cast, mana full, mon set, states set|clear (skill drills)
    void add_level();
    void add_net();
    Reply give_carried(const Args& args);   // debug_lab.cpp: `give <code> pack|belt [box] [q<n>] [unid]`
    Reply spawn_super(const Args& args);   // debug_lab.cpp: spawn super NAME [group]
    int find_superunique(const std::string& wanted) const;   // debug_lab.cpp: SuperUniques row by name or index, -1 none
    Reply quest_record(const Args& args);   // debug_lab.cpp: `quest list|set|bit|join` (the `quest` verb of debug_fight.cpp hands these over)

    std::map<std::string, Verb, std::less<>> verbs_;
    CharCreateUI& character;
    ClientSession& session;
    std::optional<Scene>& scene;
};

}  // namespace d2d::client
