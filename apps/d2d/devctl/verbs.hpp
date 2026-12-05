// SPDX-License-Identifier: GPL-3.0-or-later
// The devctl verbs that drive and read the game for scripted tests
// (docs/control_channel.md): input (click, key, move, wheel), debug
// set-ups, and reads of the game's state (state, items, npcs, monsters,
// ground, menu). The frame-level ones (info, screenshot, quit) stay in
// main.cpp; `debug`'s sub-verbs are in debug_*.cpp beside this.
#pragma once

#include "audio/audio.hpp"
#include "common.hpp"
#include "cube_verbs.hpp"
#include "debug.hpp"
#include "frontend/frontend.hpp"
#include "panels/panels.hpp"
#include "platform.hpp"
#include "scene.hpp"
#include "session.hpp"
#include "ui.hpp"
#include "window.hpp"

#include <colour_text.hpp>
#include <d2s_items.hpp>
#include <devctl.hpp>
#include <hire_list.hpp>
#include <item_verbs.hpp>
#include "vault_verbs.hpp"
#include "direct_equip.hpp"
#include "world_verbs.hpp"
#include <rules.hpp>
#include <wear.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace d2d::client {

// Click modifiers (`click x y shift|ctrl|alt`, joined with + or ,). The game
// reads SDL_GetModState() when it handles the click (shift on a pack item,
// ctrl in a store), so the verb sets that state, and a custom event queued
// after the button-up marks where main()'s loop puts it back once the frame
// that handled the click is over. No modifier: nothing here runs.
inline std::uint32_t& click_restore_event() { static std::uint32_t type = SDL_RegisterEvents(1); return type; }
inline SDL_Keymod& click_saved_mods() { static SDL_Keymod saved = SDL_KMOD_NONE; return saved; }
inline int& click_queued() { static int queued = 0; return queued; }          // markers pushed, not yet polled
inline bool& click_polled() { static bool polled = false; return polled; }     // a marker was polled this frame
// Parses the tokens after `x y`; nullopt names the unknown one in `bad`.
// Upstream's `down` or `up` may stand among them; it is returned in `press`.
inline std::optional<SDL_Keymod> parse_click_mods(const std::vector<std::string>& args, std::string& press, std::string& bad) {
    SDL_Keymod mods = SDL_KMOD_NONE;
    for (std::size_t i = 3; i < args.size(); ++i) {
        std::string token = args[i];
        for (char& c : token) if (c == '+') c = ',';
        for (std::size_t at = 0; at <= token.size();) {
            const auto end = std::min(token.find(',', at), token.size());
            std::string name = token.substr(at, end - at);
            at = end + 1;
            for (char& c : name) c = char(std::tolower(static_cast<unsigned char>(c)));
            if (name.empty()) continue;
            if ((name == "down" || name == "up") && press.empty()) press = name;
            else if (name == "shift") mods |= SDL_KMOD_LSHIFT;
            else if (name == "ctrl" || name == "control") mods |= SDL_KMOD_LCTRL;
            else if (name == "alt") mods |= SDL_KMOD_LALT;
            else { bad = name; return std::nullopt; }
        }
    }
    return mods;
}
// In the event loop: the restore marker was polled.
inline void click_mods_event(const SDL_Event& event) { if (event.type == click_restore_event()) { --click_queued(); click_polled() = true; } }
// At the end of the frame that polled it.
inline void click_mods_end_frame() {
    if (!click_polled() || click_queued() > 0) return;
    click_polled() = false;
    SDL_SetModState(click_saved_mods());
}

// `cmd skillhold <id> <x> <y> <unit> <frames> [left]` (fork lab, bot design input-cast-verbs.md section 2): the
// hand's skill held for `frames` game frames (40 ms world ticks). It sets the hand as `cmd select` does, then sends
// one held frame's UseSkill per world tick, as a held button does (input.cpp hold_hand: the latched unit while it is
// alive and targetable, else the spot, kSkill), and lets go at the end: there is no release message (a held
// button only stops sending), so letting go is: nothing more is sent. It also lets go, early, when the hero dies,
// the level changes or the game is left; `cmd skillhold status` reads the last hold.
struct VerbHold {
    int skill = 0, unit = -1, frames = 0, sent = 0, casts = 0, level = -1;
    float x = 0, y = 0;
    bool left = false, active = false, was_busy = false;
    std::uint32_t last_tick = ~0u;
    std::string end = "none";
};
inline VerbHold& verb_hold() { static VerbHold hold; return hold; }

inline std::string verb_hold_status() {
    const auto& hold = verb_hold();
    return std::format("held={} casts={} frames={} state={}\n", hold.sent, hold.casts, hold.frames, hold.active ? "running" : hold.end);
}

// Once a frame from main()'s loop (beside click_mods_end_frame).
inline void verb_hold_frame(ClientSession& session, bool in_game) {
    auto& hold = verb_hold();
    if (!hold.active) return;
    const auto let_go = [&](const char* why) { hold.active = false; hold.end = why; };
    if (!in_game || !session.world.actor || !session.world.fight.actor) return let_go("left");
    if (session.world.fight.dead()) return let_go("dead");
    if (!session.level || session.level->id != hold.level) return let_go("level");
    // casts: the hero's sequences that started while held (pmode none -> a mode)
    const bool busy = session.world.fight.actor->pmode >= 0;
    if (busy && !hold.was_busy) ++hold.casts;
    hold.was_busy = busy;
    if (hold.sent >= hold.frames) return let_go("done");
    const std::uint32_t tick = session.world.now / 40;
    if (tick == hold.last_tick) return;    // one held frame per game frame
    hold.last_tick = tick;
    int unit = hold.unit;
    float x = hold.x, y = hold.y;
    if (unit >= 0) {
        const int index = session.world.fight.monster_index(unit);
        const auto* monster = index >= 0 ? &session.world.fight.monsters[std::size_t(index)] : nullptr;
        if (monster && monster->alive() && monster->targetable()) { x = monster->unit.x; y = monster->unit.y; }
        else unit = hold.unit = -1;        // the latched target is gone: the spot (hand_hold::Held::kSkill)
    }
    const auto pick = session.skillbar.hand(hold.left);
    session.send(cmd::UseSkill{ hold.skill, x, y, unit, hold.left, pick.skill == hold.skill ? pick.item : -1 });
    ++hold.sent;
}

// A screen's name in `state` replies.
const char* screen_name(Screen screen) {
    switch (screen) {
        case Screen::Title:      return "title";
        case Screen::Credits:    return "credits";
        case Screen::CharSelect: return "charselect";
        case Screen::CharCreate: return "charcreate";
        case Screen::InGame:     return "ingame";
        case Screen::Video:      return "video";
        case Screen::Cinematics: return "cinematics";
        case Screen::Endgame:    return "endgame";
        case Screen::OtherMultiplayer: return "othermultiplayer";
        case Screen::TcpIp:      return "tcpip";
    }
    return "?";
}

// Registers them on `ch`. They capture main()'s loop locals by reference;
// the channel is only pumped inside that loop, so the captures never
// outlive it.
/**
 * Register game-loop debug commands for synthetic input and state inspection. Callbacks capture
 * loop-owned state by reference and must only be pumped while that state is alive.
 */
void register_game_verbs(d2d::devctl::Channel& channel, Window& win, Screen& screen, CharSelectUI& csu, CharCreateUI& character,
                         ClientSession& session, std::optional<Scene>& scene, Audio& audio) {
    auto click_verb = [&window = win](const std::vector<std::string>& args, std::uint8_t button) {
        if (args.size() < 3) return std::string("err click <x> <y> [down|up] [shift|ctrl|alt]\n");
        std::string press, bad;
        const auto mods = parse_click_mods(args, press, bad);
        if (!mods) return "err click <x> <y> [down|up] [shift|ctrl|alt]: unknown " + bad + "\n";
        // Args are game pixels; queued events carry window coords and get
        // converted back by SDL_ConvertEventToRenderCoordinates on poll.
        float x = 0, y = 0;
        SDL_RenderCoordinatesToWindow(window.renderer, std::stof(args[1]), std::stof(args[2]), &x, &y);
        // Motion + down land in the next frame's poll, the up a frame later
        // (a press ends the frame's poll: pointer_events.cpp).
        // `down` or `up` pushes only that one, so a press can be held for
        // frames (a player's click lasts several).
        if (*mods != SDL_KMOD_NONE) {
            if (click_queued() == 0 && !click_polled()) click_saved_mods() = SDL_GetModState();
            SDL_SetModState(SDL_Keymod(click_saved_mods() | *mods));
        }
        SDL_Event event{};
        event.motion = { .type = SDL_EVENT_MOUSE_MOTION, .windowID = SDL_GetWindowID(window.window), .x = x, .y = y };
        SDL_PushEvent(&event);
        for (auto type : { SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP }) {
            if (!press.empty() && (press == "down") != (type == SDL_EVENT_MOUSE_BUTTON_DOWN)) continue;
            event = {};
            event.button = { .type = type, .windowID = SDL_GetWindowID(window.window),
                          .button = button,
                          .down = type == SDL_EVENT_MOUSE_BUTTON_DOWN,
                          .clicks = 1, .x = x, .y = y };
            SDL_PushEvent(&event);
        }
        if (*mods != SDL_KMOD_NONE) {
            event = {};
            event.type = click_restore_event();
            SDL_PushEvent(&event);
            ++click_queued();
        }
        return std::string("ok\n");
    };
    // By value: click_verb is this function's local (a [&] would dangle).
    channel.on("click", [click_verb](const std::vector<std::string>& verb_args) { return click_verb(verb_args, SDL_BUTTON_LEFT); });
    channel.on("rclick", [click_verb](const std::vector<std::string>& verb_args) { return click_verb(verb_args, SDL_BUTTON_RIGHT); });
    // Save the character now (character_store.hpp), as leaving the game does.
    channel.on("save", [&](const std::vector<std::string>&) -> std::string {
        if (screen != Screen::InGame) return "err not in a game\n";
        const std::string err = session.save();
        if (err.empty()) return "ok\n";
        return "err " + err + "\n";
    });
    // `cube make owned=<0|1> [clvl=N] [diff=N] <hex>...`: read-only, what the
    // Cube would make of recorded items (devctl/cube_verbs.hpp).
    channel.on("cube", [&](const std::vector<std::string>& verb_args) {
        const auto* data = session.world.game_data;
        if (!data || !data->item_tables) return std::string("err nogame no game data loaded\n");
        const bool in_game = screen == Screen::InGame;
        const cube_verbs::Hero hero{ .in_game = in_game, .clvl = int(character.stats.get(d2d::d2s::kLevel)),
                                     .diff = in_game ? character.header.active_difficulty() : 0, .cls = character.header.cls, .expansion = character.expansion };
        return cube_verbs::make(data->rules, data->cube_recipes, *data->item_tables, hero, verb_args);
    });
    // A command straight to the World, as a client sends one (protocol.hpp);
    // applied at its next tick.
    channel.on("cmd", [&](const std::vector<std::string>& verb_args) {
        auto float_arg = [&](std::size_t index) { return index < verb_args.size() ? std::stof(verb_args[index]) : 0.f; };
        auto int_arg = [&](std::size_t index, int fallback = -1) { return index < verb_args.size() ? std::atoi(verb_args[index].c_str()) : fallback; };
        const std::string verb = verb_args.size() > 1 ? verb_args[1] : "";
        if (verb == "move" && verb_args.size() >= 4) session.send(cmd::Move{ float_arg(2), float_arg(3), true });
        else if (verb == "skill" && verb_args.size() >= 5) session.send(cmd::UseSkill{ int_arg(2, 0), float_arg(3), float_arg(4), int_arg(5), int_arg(6, 0) != 0, int_arg(7) });
        else if (verb == "interact" && verb_args.size() >= 3) session.send(cmd::Interact{ int_arg(2) });
        else if (verb == "pickup" && verb_args.size() >= 3) session.send(cmd::Pickup{ int_arg(2) });
        else if (verb == "resurrect") session.send(cmd::Resurrect{});
        else if (verb == "stat" && verb_args.size() >= 3) session.send(cmd::StatPoint{ int_arg(2, 0), int_arg(3, 1) });
        else if (verb == "skillpt" && verb_args.size() >= 3) session.send(cmd::SkillPoint{ int_arg(2, 0) });
        else if (verb == "select" && verb_args.size() >= 4) {
            // As the skill picker (and the touch pad's aura choice) does: the buttons first, then the message. The client
            // sends skillbar.left / .right to the World every frame when they differ from the header (walk.cpp), so a bare
            // 0x3c was undone one frame later and `state` (which reads the skillbar) never changed (deviation R08).
            const int skill = int_arg(2, 0);
            const bool left = int_arg(3, 0) != 0;
            if (!session.world.actor || session.world.fight.dead()) return std::string("err select: not in a game or dead\n");
            if (skill != 0 && !session.skill_known(session.skillbar.character.name, skill)) return std::string("err select: skill ") + std::to_string(skill) + " is not on the hero\n";
            session.skillbar.choose(left, { skill, -1 });
            if (session.net_game) session.net_game->hand(skill, left);
            session.send(cmd::SelectSkill{ skill, left });
        }
        else if (verb == "skillhold" && verb_args.size() >= 3 && verb_args[2] == "status") return verb_hold_status() + "ok\n";
        else if (verb == "skillhold" && verb_args.size() >= 7) {
            const int skill = int_arg(2, 0), frames = int_arg(6, 0);
            const bool left = int_arg(7, 0) != 0;
            if (!session.world.actor || session.world.fight.dead() || !session.level) return std::string("err skillhold: not in a game or dead\n");
            if (frames < 1 || frames > 2500) return std::string("err skillhold: frames 1..2500\n");
            if (skill != 0 && !session.skill_known(session.skillbar.character.name, skill)) return std::string("err skillhold: skill ") + std::to_string(skill) + " is not on the hero\n";
            if (verb_hold().active) return std::string("err skillhold: a hold is running\n");
            session.skillbar.choose(left, { skill, -1 });          // the hand, as `cmd select`
            if (session.net_game) session.net_game->hand(skill, left);
            session.send(cmd::SelectSkill{ skill, left });
            verb_hold() = VerbHold{ .skill = skill, .unit = int_arg(5), .frames = frames, .level = session.level->id,
                                    .x = float_arg(3), .y = float_arg(4), .left = left, .active = true };
            return std::format("ok hold={} skill={} {}\n", frames, skill, left ? "left" : "right");
        }
        else if (verb == "repair" && verb_args.size() >= 3) session.send(cmd::Repair{ int_arg(2) });   // <item id>, or -1 for the repair-all button (needs the vendor's panel open: the store npc)
        else if (verb == "tobelt" && verb_args.size() >= 3) session.send(cmd::ToBelt{ int_arg(2, 0) });   // the held item into belt box n (0..15)
        else if (verb == "belt" && verb_args.size() >= 4 && verb_args[2] == "put") {   // belt put <item> [box]: a pack item to the belt (no shift-click in d2d)
            session.send(cmd::ToCursor{ int_arg(3) });
            session.send(cmd::ToBelt{ int_arg(4, 0) });
        }
        else if (verb == "belt" && verb_args.size() >= 3) session.send(cmd::UseBelt{ int_arg(2, 0), verb_args.size() >= 4 && verb_args[3] == "merc" });
        else if (verb == "waypoint" && verb_args.size() >= 4) session.send(cmd::Waypoint{ int_arg(2), int_arg(3, 0) });
        else if (verb == "caravan" && verb_args.size() >= 3) session.send(cmd::Caravan{ int_arg(2) });
        else if (verb == "imbue" && verb_args.size() >= 3) session.send(cmd::Imbue{ int_arg(2), int_arg(3, session.held ? session.held->id : -1) });   // [item]: the held one
        else if (verb == "place" && verb_args.size() >= 3) session.send(cmd::ObjectItem{ int_arg(2), int_arg(3, session.held ? session.held->id : -1), true });   // into an object's panel (the orifice)
        else if (verb == "hand" && verb_args.size() >= 3) session.send(cmd::ToCursor{ int_arg(2) });
        else if (verb == "use" && verb_args.size() >= 3) session.send(cmd::UseItem{ int_arg(2) });
        else if (verb == "grid" && verb_args.size() >= 4)    // the held item into the inventory (or "cube") at col, row
            session.send(cmd::ToGrid{ verb_args.size() >= 5 && verb_args[4] == "cube" ? d2d::d2s::item_panel::kCube : verb_args.size() >= 5 && verb_args[4] == "stash" ? d2d::d2s::item_panel::kStash : d2d::d2s::item_panel::kInventory, int_arg(2), int_arg(3) });
        else if (verb == "body" && verb_args.size() >= 3) session.send(cmd::ToBody{ int_arg(2, 0) });   // the held item onto body slot n (1..10): what item equip sends
        else if (verb == "merc" && verb_args.size() >= 3) session.send(cmd::MercItem{ int_arg(2, 0) });     // 0x61: slot 0 gives the held item to the merc, 1..10 takes that slot into the hand: what item merc-equip sends
        else if (verb == "drop" && verb_args.size() >= 3) session.send(cmd::Drop{ int_arg(2) });             // the held item onto the ground
        else if (verb == "idwith" && verb_args.size() >= 4) session.send(cmd::IdentifyWith{ int_arg(2), int_arg(3) });   // scroll/tome id, item id
        else if (verb == "stashgold" && verb_args.size() >= 4) session.send(cmd::StashGold{ int_arg(2, 0), verb_args[3] == "deposit" });
        else if (verb == "transmute") session.send(cmd::Transmute{});
        else if (verb == "said" && verb_args.size() >= 4) session.send(cmd::QuestMessage{ int_arg(2), int_arg(3, 0) });
        else if (verb == "chat" && verb_args.size() >= 3) session.send(cmd::Chat{ int_arg(2) });
        else if (verb == "trade" && verb_args.size() >= 3) session.send(cmd::OpenTrade{ int_arg(2), int_arg(3, 0) != 0 });
        else if (verb == "buy" && verb_args.size() >= 3) session.buy_stock(int_arg(2));
        else if (verb == "sell" && verb_args.size() >= 3) session.send(cmd::Sell{ int_arg(2) });
        else if (verb == "close") session.send(cmd::CloseTrade{});
        else return std::string("err cmd move <x> <y> | skill <id> <x> <y> [unit] [left] | interact <npc> | pickup <unit> | resurrect"
                                " | stat <stat> [n] | skillpt <index> | select <skill> <left> | skillhold <id> <x> <y> <unit> <frames> [left] | skillhold status | belt <slot> | belt put <item> [box] | tobelt <box> | waypoint <npc> <level>"
                                " | caravan <npc> | imbue <npc> [item] | place <object> [item] | hand <item> | body <slot> | drop <item> | idwith <tool> <item> | stashgold <n> deposit|withdraw | grid <col> <row> | use <item> | said <npc> <string> | chat <npc|-1>"
                                " | trade <npc> [gamble] | buy <stock> | sell <item> | repair <item|-1> | close\n");
        return std::string("ok\n");
    });
    channel.on("key", [&](const std::vector<std::string>& args) {
        if (args.size() < 2) return std::string("err key <name>\n");
        SDL_Keycode key = SDL_GetKeyFromName(args[1].c_str());
        // A name with a space as underscores (`key AC_Back`, Android's Back).
        if (key == SDLK_UNKNOWN) { std::string spaced = args[1]; std::ranges::replace(spaced, '_', ' '); key = SDL_GetKeyFromName(spaced.c_str()); }
        if (key == SDLK_UNKNOWN) return std::string("err unknown key\n");
        for (auto type : { SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_UP }) {
            SDL_Event event{};
            event.key.type = type;
            event.key.windowID = SDL_GetWindowID(win.window);
            event.key.key = key;
            event.key.down = type == SDL_EVENT_KEY_DOWN;
            SDL_PushEvent(&event);
        }
        return std::string("ok\n");
    });
    // A virtual pad (SDL's, plugged in on first use) holds a button (or a
    // trigger, all the way) down or lets it go; the next frame's sample
    // reads it, as a real pad's.
    channel.on("pad", [](const std::vector<std::string>& args) {
        // Virtual SDL pads 0..3, each plugged in at its first use: `pad [n] <button> down|up`,
        // `pad [n] axis <leftx|lefty|rightx|righty> <-1..1>`, `pad <n> plug [deck]` (deck: the
        // Steam Deck's own controls' ids), `pad <n> unplug`.
        static std::array<SDL_Joystick*, 4> virtual_pads{};
        std::size_t first = 1, which = 0;
        if (args.size() > 1 && args[1].size() == 1 && args[1][0] >= '0' && args[1][0] <= '3') { which = std::size_t(args[1][0] - '0'); first = 2; }
        const auto word = [&](std::size_t nth) { return first + nth < args.size() ? args[first + nth] : std::string(); };
        auto& handle = virtual_pads[which];
        const auto plug = [&](bool deck) -> std::string {
            if (handle) return {};
            SDL_VirtualJoystickDesc desc;
            SDL_INIT_INTERFACE(&desc);
            desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
            desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
            desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
            desc.vendor_id = deck ? 0x28de : 0x0d2d;
            desc.product_id = deck ? 0x1205 : Uint16(0x0100 + which);   // one key per index: a replug is the same pad
            desc.name = deck ? "devctl Steam Deck pad" : "devctl pad";
            const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
            handle = id ? SDL_OpenJoystick(id) : nullptr;
            return handle ? std::string() : "err " + std::string(SDL_GetError()) + "\n";
        };
        if (word(0) == "plug") { const auto err = plug(word(1) == "deck"); return err.empty() ? std::string("ok\n") : err; }
        if (word(0) == "unplug") {
            if (handle) { const SDL_JoystickID id = SDL_GetJoystickID(handle); SDL_CloseJoystick(handle); SDL_DetachVirtualJoystick(id); handle = nullptr; }
            return std::string("ok\n");
        }
        if (word(0) == "axis") {
            const SDL_GamepadAxis stick = SDL_GetGamepadAxisFromString(word(1).c_str());
            if (stick == SDL_GAMEPAD_AXIS_INVALID || word(2).empty()) return std::string("err pad [n] axis <leftx|lefty|rightx|righty> <-1..1>\n");
            if (const auto err = plug(false); !err.empty()) return err;
            SDL_SetJoystickVirtualAxis(handle, stick, Sint16(std::clamp(std::stof(word(2)), -1.f, 1.f) * SDL_JOYSTICK_AXIS_MAX));
            return std::string("ok\n");
        }
        if (word(1) != "down" && word(1) != "up") return std::string("err pad [n] <button> down|up\n");
        const SDL_GamepadButton button = SDL_GetGamepadButtonFromString(word(0).c_str());
        const SDL_GamepadAxis trigger = SDL_GetGamepadAxisFromString(word(0).c_str());
        const bool is_trigger = trigger == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || trigger == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
        if (button == SDL_GAMEPAD_BUTTON_INVALID && !is_trigger) return std::string("err unknown button (a, b, x, y, dpleft, leftshoulder, lefttrigger, ...)\n");
        if (const auto err = plug(false); !err.empty()) return err;
        // Raw joystick triggers rest at -32768; SDL maps that to gamepad zero.
        if (is_trigger) SDL_SetJoystickVirtualAxis(handle, trigger, word(1) == "down" ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
        else SDL_SetJoystickVirtualButton(handle, button, word(1) == "down");
        return std::string("ok\n");
    });
    channel.on("text", [&](const std::vector<std::string>& args) {
        if (args.size() < 2) return std::string("err text <words>\n");
        static std::string typed;   // SDL keeps the pointer until the event is read
        typed.clear();
        for (std::size_t index = 1; index < args.size(); ++index) typed += (index > 1 ? " " : "") + args[index];
        SDL_Event event{};
        event.text = { .type = SDL_EVENT_TEXT_INPUT, .windowID = SDL_GetWindowID(win.window), .text = typed.c_str() };
        SDL_PushEvent(&event);
        return std::string("ok\n");
    });
    channel.on("move", [&](const std::vector<std::string>& args) {
        if (args.size() < 3) return std::string("err move <x> <y>\n");
        float x = 0, y = 0;
        SDL_RenderCoordinatesToWindow(win.renderer, std::stof(args[1]), std::stof(args[2]), &x, &y);
        SDL_Event event{};
        event.motion = { .type = SDL_EVENT_MOUSE_MOTION, .windowID = SDL_GetWindowID(win.window), .x = x, .y = y };
        SDL_PushEvent(&event);
        return std::string("ok\n");
    });
    channel.on("touch", [&window = win](const std::vector<std::string>& args) {
        if (args.size() != 5) return std::string("err touch <finger> down|move|up|cancel <x> <y>\n");
        SDL_Event event{};
        event.type = args[2] == "down" ? SDL_EVENT_FINGER_DOWN : args[2] == "move" ? SDL_EVENT_FINGER_MOTION
                   : args[2] == "up" ? SDL_EVENT_FINGER_UP : args[2] == "cancel" ? SDL_EVENT_FINGER_CANCELED : SDL_EVENT_FIRST;
        if (event.type == SDL_EVENT_FIRST) return std::string("err touch phase\n");
        event.tfinger.touchID = 1;
        event.tfinger.fingerID = std::strtoull(args[1].c_str(), nullptr, 10);
        event.tfinger.windowID = SDL_GetWindowID(window.window);
        event.tfinger.x = std::stof(args[3]) / float(window.view_w);
        event.tfinger.y = std::stof(args[4]) / float(kScreenHeight);
        SDL_PushEvent(&event);
        return std::string("ok\n");
    });
    channel.on("wheel", [&](const std::vector<std::string>& args) {
        if (args.size() < 2) return std::string("err wheel <dy>\n");
        SDL_Event event{};
        event.wheel = { .type = SDL_EVENT_MOUSE_WHEEL, .windowID = SDL_GetWindowID(win.window),
                     .y = float(std::stoi(args[1])) };
        SDL_PushEvent(&event);
        return std::string("ok\n");
    });
    // `debug <sub-verb>`: debug_*.cpp, one handler each.
    channel.on("debug", [debug = std::make_shared<DebugVerbs>(character, session, scene)](const std::vector<std::string>& args) {
        return debug->run(args);
    });
    // `labels [on|off|toggle|status]`: the ground item name labels ("Show Items", Alt held), kept on until set off (not a key
    // press a click or a focus change can release). Same flag family as the item verbs (--item-verbs, implied by
    // --lab-verbs). Every form answers the state read back: `ok labels=on|off`. The flag lives in ClientSession::alt_held, which no
    // game start, Character Select switch or save resets within one process; a new process starts off.
    channel.on("labels", [&session](const std::vector<std::string>& label_args) {
        if (!DebugVerbs::item_verbs()) return std::string("err lab verbs off: labels needs d2d --item-verbs\n");
        const std::string what = label_args.size() > 1 ? label_args[1] : "status";
        if (label_args.size() > 2 || (what != "on" && what != "off" && what != "toggle" && what != "status"))
            return std::string("err labels [on|off|toggle|status]\n");
        if (what == "on") session.alt_held = true;
        else if (what == "off") session.alt_held = false;
        else if (what == "toggle") session.alt_held = !session.alt_held;
        return std::string(session.alt_held ? "labels=on\nok\n" : "labels=off\nok\n");
    });
    // Capabilities the bot can feature-detect: `caps` lists the verb names this build answers (item verbs only with
    // --lab-verbs; they are lab tooling like the debug set-ups).
    channel.on("caps", [](const std::vector<std::string>&) {
        std::string list = "state.caps,input.select,input.repair,input.menu-choose,input.item-equip,input.item-unequip,input.item-move,input.item-identify,input.item-drop,input.gold-stash,input.buy,input.sell,input.waypoint,input.portal,input.pickup,input.use-item,input.cast-unit,input.cast-point,input.cast-hold";
        if (DebugVerbs::item_verbs()) list += ",ui.labels";
        if (DebugVerbs::item_verbs()) list += ",item.equip,item.unequip,item.move,item.identify,item.drop,gold.stash,item.merc-equip,item.merc-unequip";
        if (DebugVerbs::read_combat()) list += ",read.minions,read.skillstate,read.combat-events";
        if (DebugVerbs::vault_verbs()) list += ",ground.full,ground.take,item.full,item.create,item.vault,item.decode,item.price,vault.stats";
        if (DebugVerbs::item_verbs() || DebugVerbs::vault_verbs()) list += ",item.equipdirect,item.unequipdirect,item.wearset";
        if (DebugVerbs::vault_pay()) list += ",vault.paygold,vault.creditgold";
        list += ",cube.make";   // the read-only dry transmute (devctl/cube_verbs.hpp): no flag, it changes nothing
        return "caps=" + list + "\nok\n";
    });
    // item equip <id> [slot] | unequip <id> | move <id> <inv|cube|stash> <col> <row> | identify <id> [tool-id] | drop <id>
    // and gold deposit|withdraw <n>: the server's own item handlers (ToCursor, ToBody, ToGrid, IdentifyWith, Drop,
    // StashGold) in one step, planned first on a copy with the same rules (components/game/item_verbs.hpp). A refusal
    // moves nothing and answers `err <code> <why>`; the commands are applied at the next tick, so read `items`.
    // Stash and stash gold only at the chest: the same 2 cell test the stash panel opens with.
    auto item_verb = [&](const std::vector<std::string>& verb_args) {
        if (verb_args.size() >= 2 && verb_args[0] == "item" && (verb_args[1] == "equipdirect" || verb_args[1] == "unequipdirect" || verb_args[1] == "wearset")) {
            if (!DebugVerbs::item_verbs() && !DebugVerbs::vault_verbs()) return std::string("err lab verbs off: item ") + verb_args[1] + " needs d2d --item-verbs\n";
            if (DebugVerbs::measured_run()) return std::string("err measured run: item ") + verb_args[1] + " is refused\n";
            if (!scene || !session.world.actor || !session.world.game_data || !session.world.game_data->item_tables) return std::string("err not in a game\n");
            if (verb_args[1] == "equipdirect") return vault::direct::equip_reply(session.world, *session.world.game_data, verb_args);
            if (verb_args[1] == "unequipdirect") return vault::direct::unequip_reply(session.world, *session.world.game_data, verb_args);
            return vault::direct::wearset_reply(session.world, *session.world.game_data, verb_args);
        }
        if (verb_args.size() >= 2 && verb_args[0] == "item" && (verb_args[1] == "full" || verb_args[1] == "create" || verb_args[1] == "purge" || verb_args[1] == "vault" || verb_args[1] == "decode" || verb_args[1] == "price")) {
            if (!DebugVerbs::vault_verbs()) return std::string("err vault verbs off: item ") + verb_args[1] + " needs d2d --vault-verbs\n";
            if (!scene || !session.world.actor || !session.world.game_data || !session.world.game_data->item_tables) return std::string("err not in a game\n");
            auto& carried = session.world.actor->character;
            if (verb_args[1] == "price") return vault::item_price(scene->rules, *session.world.game_data->item_tables, vault::file_version(carried.header), carried.header, verb_args);
            if (verb_args[1] == "decode") return vault::item_decode(*session.world.game_data->item_tables, vault::file_version(carried.header), verb_args);
            if (verb_args[1] == "full") return vault::item_full(carried.items, *session.world.game_data->item_tables, verb_args.size() >= 3 ? std::atoi(verb_args[2].c_str()) : -1,
                                                                [&](const d2d::d2s::Item& item) { return scene->inv_tint_colour(item); });
            if (verb_args[1] == "purge") return vault::item_purge(carried.items, verb_args.size() >= 3 ? std::atoi(verb_args[2].c_str()) : -1);
            const bool dead = session.world.fight.dead();
            if (verb_args[1] == "vault") return vault::item_vault(carried.items, *session.world.game_data->item_tables, verb_args.size() >= 3 ? std::atoi(verb_args[2].c_str()) : -1, dead);
            return vault::item_create(*scene, *session.world.game_data, carried, verb_args, dead);
        }
        const std::string usage = "err item equip <id> [slot] | unequip <id> | merc-equip <id> | merc-unequip <head|torso|rhand|lhand> | move <id> <inv|cube|stash> <col> <row> | identify <id> [tool] | drop <id> ; gold deposit|withdraw <n>\n";
        // Promoted to ordinary input (Q13, ADR 0021; differential tests/input_items_diff_d2d.py): each is the client's own messages
        // (ToCursor, ToBody, ToGrid, Drop, IdentifyWith, StashGold) in order, no flag. merc-equip / merc-unequip stay behind --item-verbs.
        const bool input_item = verb_args.size() >= 2 && ((verb_args[0] == "item" && (verb_args[1] == "equip" || verb_args[1] == "unequip" || verb_args[1] == "move"
                                                                                       || verb_args[1] == "identify" || verb_args[1] == "drop"))
                                                          || (verb_args[0] == "gold" && (verb_args[1] == "deposit" || verb_args[1] == "withdraw")));
        if (!input_item && !DebugVerbs::item_verbs()) return std::string("err lab verbs off: ") + verb_args[0] + " needs d2d --item-verbs\n";
        if (!scene || !session.world.actor || !session.world.level) return std::string("err not in a game\n");
        namespace iv = d2d::game::item_verbs;
        const auto& world = session.world;
        const auto& actor = *world.actor;
        const bool gold = verb_args[0] == "gold";
        if (verb_args.size() < 3) return usage;
        const std::string& what = verb_args[1];
        const auto num = [&](std::size_t at, int fallback = -1) { return at < verb_args.size() ? std::atoi(verb_args[at].c_str()) : fallback; };
        const int cls = actor.character.header.cls;
        // At the chest: the stash panel is open (the client opens it only when the hero walked up to the chest) and the hero
        // still stands within 3 cells of a stash object. interact_npc is not used: it is cleared once the panel opened.
        bool at_chest = false;
        if (session.stash_open)
            for (const auto& npc : world.level->npcs)
                if (npc.operate_fn == d2d::rules::operate_fn::kStash && std::hypot(npc.x - actor.player.x, npc.y - actor.player.y) < 3.f) at_chest = true;
        iv::Plan plan;
        const auto& items = actor.character.items;
        if (gold) {
            if (what != "deposit" && what != "withdraw") return usage;
            plan = iv::plan_gold(actor.character.stats, what == "deposit", std::atoll(verb_args[2].c_str()), at_chest);
        } else if (what == "equip") plan = iv::plan_equip(*scene, cls, items, actor.character.stats, actor.held, num(2), verb_args.size() > 3 ? num(3) : 0);
        else if (what == "unequip") plan = iv::plan_unequip(*scene, cls, items, actor.held, num(2));
        else if (what == "move" && verb_args.size() >= 6) {
            const std::string& panel = verb_args[3];
            const int code = panel == "inv" ? d2d::d2s::item_panel::kInventory : panel == "cube" ? d2d::d2s::item_panel::kCube : panel == "stash" ? d2d::d2s::item_panel::kStash : 0;
            plan = iv::plan_move(*scene, cls, actor.character.expansion, items, actor.held, num(2), code, num(4), num(5), at_chest);
        }
        else if (what == "merc-equip" || what == "merc-unequip") {
            const auto merc = iv::merc_view(world, *scene);
            plan = what == "merc-equip" ? iv::plan_merc_equip(*scene, cls, items, actor.held, merc, num(2))
                                        : iv::plan_merc_unequip(*scene, cls, items, actor.held, merc, iv::merc_slot_of(verb_args[2]));
        }
        else if (what == "identify") plan = iv::plan_identify(items, num(2), verb_args.size() > 3 ? num(3) : -1, at_chest);
        else if (what == "drop") plan = iv::plan_drop(items, actor.held, num(2), world.fight.dead());
        else return usage;
        if (!plan.error.empty()) return "err " + plan.error + " " + plan.detail + "\n";
        if (plan.noop) return std::format("noop slot={} at={},{}\nok\n", plan.slot, plan.to_col, plan.to_row);
        for (const auto& command : plan.commands) session.send(command);
        if (gold) return std::format("gold bank={} carried={}\nok\n", plan.bank, plan.carried);
        return std::format("{} id={} slot={} displaced={} at={},{}\nok\n", what, num(2), plan.slot, plan.displaced, plan.to_col, plan.to_row);
    };
    // buy, sell, waypoint, portal, pickup: the client's own messages with the refusal named first (devctl/world_verbs.hpp). Input, no flag.
    channel.on("buy", [&](const std::vector<std::string>& a) { return world_verbs::buy(session, scene, a); });
    channel.on("sell", [&](const std::vector<std::string>& a) { return world_verbs::sell(session, scene, a); });
    channel.on("waypoint", [&](const std::vector<std::string>& a) { return world_verbs::waypoint(session, scene, a); });
    channel.on("portal", [&](const std::vector<std::string>& a) { return world_verbs::portal(session, scene, a); });
    channel.on("pickup", [&](const std::vector<std::string>& a) { return world_verbs::pickup(session, scene, a); });
    channel.on("vault", [](const std::vector<std::string>& vault_args) {
        if (!DebugVerbs::vault_verbs()) return std::string("err vault verbs off: vault needs d2d --vault-verbs\n");
        if (vault_args.size() >= 2 && vault_args[1] == "stats") return vault::stats();
        return std::string("err vault stats\n");
    });
    channel.on("item", item_verb);
    channel.on("gold", item_verb);
    // Every item of the in-game character with its hover text, one item
    // per paragraph (headless check for the tooltips).
    channel.on("items", [&](const std::vector<std::string>&) {
        if (!scene) return std::string("err no scene\n");
        std::string out;
        const auto hover_wearer = d2d::game::wearer(*scene, character.character_class, character.items, character.stats);
        for (const auto& item : character.items) {
            out += "[" + item.code + " loc=" + std::to_string(item.location) + " slot=" + std::to_string(item.slot)
                 + " q=" + std::to_string(item.quality) + " panel=" + std::to_string(item.panel) + " id=" + std::to_string(item.id)
                 + std::format(" size={}x{}", d2d::rules::item_size(scene->rules, item.code).first, d2d::rules::item_size(scene->rules, item.code).second)
                 + " at=" + std::to_string(item.column) + "," + std::to_string(item.row) + "]\n";
            for (const auto& line : item_lines(*scene, item, hover_wearer.lvl, &hover_wearer))
                out += "  " + d2d::tbl::plain_text(line.text) + "\n";
        }
        return out + "ok\n";
    });
    // Named NPCs/objects with their feet on screen (game pixels) and
    // whether they have an NPC menu: "<name>\t<x>\t<y>\t<menu 0/1>".
    channel.on("npcs", [&](const std::vector<std::string>&) {
        if (!scene) return std::string("err no scene\n");
        std::string out;
        for (std::size_t i = 0; i < session.level->npcs.size(); ++i) {
            const auto& npc = session.level->npcs[i];
            const auto& states = session.view.npc_states;            // as drawn (a LAN joiner's are the host's)
            if (npc.name.empty() || (i < states.size() && states[i].hidden)) continue;
            const bool live = i < states.size() && !npc.path.empty();
            const float dx = (live ? states[i].x : npc.x) - session.player.x, dy = (live ? states[i].y : npc.y) - session.player.y;
            const int screen_x = int(kScreenWidth) / 2 + int(std::lround((dx - dy) * (kIsoW / 2)));
            const int screen_y = kViewY + int(std::lround((dx + dy) * (kIsoH / 2)));
            const bool menu = std::ranges::any_of(kNpcMenus, [&](const NpcMenu& menu_entry) { return menu_entry.hc_idx == npc.hc_idx; });
            out += std::format("{}\t{}\t{}\t{}\t{}\t{:.1f}\t{:.1f}\n", npc.name, screen_x, screen_y, menu ? 1 : 0, i, dx + session.player.x, dy + session.player.y);
        }
        return out + "ok\n";
    });
    // The Blood Moor's monsters (kept while in town too):
    // "<id>\t<x>\t<y>\t<sx>\t<sy>\t<hp>/<max>\t<mode>" — cells in the moor,
    // feet on screen (game pixels, meaningful while in the moor).
    channel.on("monsters", [&](const std::vector<std::string>&) {
        if (!scene) return std::string("err no scene\n");
        std::string out;
        for (const auto& monster : session.net_game ? session.view.monsters : session.fight.monsters) {   // a joined game: the host's
            if (monster.gone) continue;                                                        // left the game (the Dark Wanderer)
            const float dx = monster.unit.x - session.player.x, dy = monster.unit.y - session.player.y;
            const int screen_x = int(kScreenWidth) / 2 + int(std::lround((dx - dy) * (kIsoW / 2)));
            const int screen_y = kViewY + int(std::lround((dx + dy) * (kIsoH / 2)));
            static constexpr std::array<const char*, 5> kBoss = { "-", "champion", "unique", "superunique", "minion" };
            std::string mods;
            for (const int mod : monster.mods) mods += (mods.empty() ? "" : ",") + std::to_string(mod);
            const std::string row = monster.seq_frame >= 0 ? std::format("{}:{}", monster.seq_mode, monster.seq_frame) : "-";   // a sequence's row as drawn
            out += std::format("{}\t{:.2f}\t{:.2f}\t{}\t{}\t{}/{}\t{}\t{}\t{}\tlvl{}\t{}\t#{}\t{}\n", scene->monsters.types[std::size_t(monster.type)].id,
                               monster.unit.x, monster.unit.y, screen_x, screen_y, monster.hit_points, monster.stats.hit_points, monster.mode, kBoss[std::size_t(monster.boss)], mods.empty() ? "-" : mods,
                               monster.stats.level, monster.npc.name, monster.id, row);
        }
        return out + "ok\n";
    });
    // Loot on the ground: "<code>\t<label>\t<sx>\t<sy>" (feet on screen, game pixels).
    channel.on("ground", [&](const std::vector<std::string>& ground_args) {
        if (ground_args.size() >= 2 && (ground_args[1] == "full" || ground_args[1] == "take")) {
            if (!DebugVerbs::vault_verbs()) return "err vault verbs off: ground " + ground_args[1] + " needs d2d --vault-verbs\n";
            const auto& game_data = session.world.game_data;
            if (!game_data || !game_data->item_tables) return std::string("err not in a game\n");
            if (ground_args[1] == "take") {
                if (session.net_game) return std::string("err state joined game: the floor is the host's\n");
                if (ground_args.size() < 3) return std::string("err ground take <id>\n");
                return vault::ground_take(session.loot.ground, *game_data->item_tables, std::atoi(ground_args[2].c_str()), session.world.fight.dead());
            }
            return vault::ground_full(session.net_game ? session.view.ground : session.loot.ground, *game_data->item_tables, ground_args.size() >= 3 ? std::atoi(ground_args[2].c_str()) : -1,
                                     [&](const d2d::d2s::Item& item) { return scene ? scene->inv_tint_colour(item) : std::pair<int, int>{ 0, -1 }; });
        }
        std::string out;
        for (const auto& ground_item : session.net_game ? session.view.ground : session.loot.ground) {   // a joined game: the host's
            const float dx = ground_item.x - session.player.x, dy = ground_item.y - session.player.y;
            out += std::format("{}\t{}\t{}\t{}\t#{}\t{:.1f}\t{:.1f}\n", ground_item.item.code, d2d::tbl::plain_text(ground_item.label),
                               int(kScreenWidth) / 2 + int(std::lround((dx - dy) * (kIsoW / 2))),
                               kViewY + int(std::lround((dx + dy) * (kIsoH / 2))), ground_item.id, ground_item.x, ground_item.y);
        }
        return out + "ok\n";
    });
    // The open NPC menu's lines: "<text>\t<x>\t<y>" with a point inside
    // each (game pixels), header first; then its list box's rows shown.
    channel.on("menu", [&](const std::vector<std::string>& menu_args) {
        // menu choose <text>: the line whose text matches (case-insensitive, first non-header one) is chosen as if pressed, with no
        // pointer: the same branch the click takes in ClientSession::update (menu_choose). The hire list's rows are not lines.
        if (menu_args.size() >= 3 && menu_args[1] == "choose") {
            if (session.npc_menu.npc < 0) return std::string("err menu: no NPC menu is open\n");
            std::string want = menu_args[2];
            for (std::size_t i = 3; i < menu_args.size(); ++i) want += " " + menu_args[i];
            auto lower = [](std::string text) { for (auto& c : text) c = char(std::tolower((unsigned char)c)); return text; };
            for (std::size_t i = 0; i < session.npc_menu.lines.size(); ++i) {
                const auto& line = session.npc_menu.lines[i];
                if (!line.header && lower(line.text) == lower(want)) { session.menu_choose = int(i); return std::string("ok\n"); }
            }
            return "err menu: no line \"" + want + "\"\n";
        }
        std::string out;
        int base = session.npc_menu.y;
        for (const auto& line : session.npc_menu.lines) {
            base += line.height;
            out += line.text + "\t" + std::to_string(session.npc_menu.x + session.npc_menu.box_width / 2) + "\t"
                 + std::to_string(base - 4) + "\n";
        }
        if (const auto& list = session.npc_menu.list) {   // the list box's rows shown, after the lines: each row's first line
            const auto counts = session.npc_menu.list_lines();
            const int first = session.npc_menu.scroll;
            int top = 0;
            const int shown = d2d::rules::list_rows_shown(list->box, counts, first);   // all fitting: the whole count, not the count from `first`
            for (int row = first; row < first + shown && row < int(list->rows.size()); ++row) {
                const int tall = counts[std::size_t(row)] * list->box.line_height;
                out += list->rows[std::size_t(row)].lines[0] + "\t" + std::to_string(list->box.x + 0x20) + "\t" + std::to_string(list->box.y + 0xc + top + tall / 2) + "\n";
                top += tall + list->box.row_gap;
            }
        }
        return out + "ok\n";
    });
    channel.on("state", [&](const std::vector<std::string>&) {
        return std::string("screen=") + screen_name(screen)
             + " save=" + std::to_string(csu.selected)
             + " scroll=" + std::to_string(csu.scroll)
             + " class=" + std::to_string(character.selected)
             + " name=" + (screen == Screen::CharSelect && scene && csu.selected >= 0 && std::size_t(csu.selected) < scene->saves.size()
                           ? std::string(scene->saves[std::size_t(csu.selected)].name) : character.name)
             + " hardcore=" + (character.hardcore ? "1" : "0")
             + " difficulty=" + std::to_string((screen == Screen::CharSelect && scene && csu.selected >= 0 && std::size_t(csu.selected) < scene->saves.size()
                                                ? scene->saves[std::size_t(csu.selected)] : character.header).active_difficulty())
             + (csu.pick_difficulty ? "?" : "")
             + " cam=" + std::format("{:.2f},{:.2f}", session.player.x, session.player.y)
             + " walking=" + (session.player.walking ? "1" : "0") + " dir=" + std::to_string(session.player.dir)
             + " saves=" + std::to_string(scene ? scene->saves.size() : 0)
             + " aura=" + std::to_string(session.view.aura)
             + " hotkeys=" + [&] {
                 std::string out;
                 for (const auto binding : session.character.header.hotkeys) {
                     if (!out.empty()) out += ",";
                     out += std::to_string(binding);
                 }
                 return out;
             }()
             + " character_panel=" + std::to_string(session.char_open)
             + " quests=" + std::to_string(session.quest_log.open)
             + " touch_page=" + std::to_string(session.touch_input.alternate)
             + " touch_last=" + (session.last_device == touch::LastDevice::Touch ? "1" : "0")
             + " touch_aiming=" + std::to_string(session.touch_input.aiming)
             + " touch_item_finger=" + std::to_string(session.touch_item_finger)
             + " touch_skill=" + std::to_string(session.touch_input.preview.skill)
             + " touch_target=" + std::to_string(session.touch_input.preview.unit)
             + " touch_point=" + std::to_string(session.touch_input.preview.x) + "," + std::to_string(session.touch_input.preview.y)
             + " touch_move=" + std::to_string(session.touch_input.move_x) + "," + std::to_string(session.touch_input.move_y)
             + " pad_south=" + [&] {
                   const auto found = session.skill_sheets.find(session.sheet_key(character.name));
                   return std::to_string(found == session.skill_sheets.end() ? 0 : found->second.slot(false, 0));
               }()
             + " panel_tab=" + std::to_string(session.pad_panel())
             + " radial_skill=" + std::to_string(session.wheel_at >= 0 && session.wheel_at < int(session.wheel_ids.size()) ? session.wheel_ids[std::size_t(session.wheel_at)] : -1)
             + " radial_at=" + std::to_string(session.wheel_at)
             + " assignment=" + session.assignment_feedback
             + " inventory=" + (session.inv_open ? "1" : "0")
             + " identify=" + std::to_string(session.identify_with)
             + " pad_field=" + (session.pad_field() ? "1" : "0")
             + " stash=" + (session.stash_open ? "1" : "0")
             + " cube=" + (session.cube_open ? "1" : "0")
             + " store=" + std::to_string(session.store.npc >= 0 ? session.store.vendor : -1) + " store_tab=" + std::to_string(session.store.tab)
             + " gold=" + std::to_string(character.stats.get(d2d::d2s::kGold))
             + " statpts=" + std::to_string(character.stats.get(d2d::d2s::kStatPts))
             + " str=" + std::to_string(character.stats.get(d2d::d2s::kStr))
             + " life=" + std::to_string(character.stats.fixed(d2d::d2s::kLife)) + "/" + std::to_string(character.stats.fixed(d2d::d2s::kMaxLife))
             + " mana=" + std::to_string(character.stats.fixed(d2d::d2s::kMana)) + "/" + std::to_string(character.stats.fixed(d2d::d2s::kMaxMana))
             + " stamina=" + std::to_string(character.stats.values[d2d::d2s::kStamina]) + "/" + std::to_string(character.stats.values[d2d::d2s::kMaxStamina])
             + " level=" + std::to_string(character.stats.get(d2d::d2s::kLevel)) + " exp=" + std::to_string(character.stats.get(d2d::d2s::kExp))
             + " pmode=" + (session.hero.pmode >= 0 ? kModeCode[session.hero.pmode] : "-")
             + " missiles=" + std::to_string(session.fight.missiles.size())
             + " pets=" + [&]() -> std::string { std::string list; for (const auto& pet : session.hero.pets) list += (list.empty() ? "" : ",") + std::to_string(pet.monster.hit_points) + "/" + std::to_string(pet.monster.stats.hit_points) + ":" + std::string(pet.monster.mode); if (list.empty()) return "-"; return list; }()
             + " lskill=" + std::to_string(session.skillbar.left) + " rskill=" + std::to_string(session.skillbar.right)
             + " picker=" + std::to_string(session.skillbar.picking) + " hover=" + std::to_string(session.hovered_npc) + " hireling=" + std::to_string(int(session.hireling.open)) + " help=" + std::to_string(int(session.help.open)) + " wset=" + std::to_string(character.header.weapon_set)
             + " gamemenu=" + std::to_string(session.game_menu.open ? session.game_menu.menu + 1 : 0) + ":" + std::to_string(session.game_menu.sel)
             + " mini=" + (session.mini.open ? "1" : "0") + " volume=" + std::to_string(audio.master_volume) + "," + std::to_string(audio.music_volume)
             + " charges=" + [&]() -> std::string {
                   std::string charges;
                   for (const auto& charge : session.hero.charges) charges += std::format("{}{}:{}", charges.empty() ? "" : ",", charge.skill, charge.count);
                   if (charges.empty()) return "-";
                   return charges;
               }()
             + " skillpts=" + std::to_string(character.stats.get(d2d::d2s::kSkillPts))
             + " tree=" + (session.tree_open ? std::to_string(session.tree_tab) : "0")
             + " waypoint=" + std::to_string(session.waypoint.open ? int(scene->waypoint_levels[std::size_t(session.waypoint.tab)].size()) : 0)
             + " items=" + std::to_string(character.items.size())
             + " held=" + (session.held ? session.held->code : "-")
             + " useitem=" + std::to_string(int(session.use_item.state))
             + " unid=" + std::to_string(d2d::rules::unidentified(character.items))
             + " merc=" + (session.merc ? std::format("{:.1f},{:.1f}", session.merc->unit.x, session.merc->unit.y) + ":" + session.hero.merc_npc->code : std::string("-"))
             + " menu=" + std::to_string(session.npc_menu.npc >= 0 ? int(session.npc_menu.lines.size()) : 0)
             + " automap=" + std::to_string(session.automap.open ? int(session.automap.cells.size()) : 0)
             + " speech=" + std::to_string(session.speech.npc >= 0 ? int(session.speech.lines.size()) : 0)
             + " voice=" + std::to_string(audio.voice_sound())
             + " music=" + std::to_string(audio.music.sound)
             + " music_old=" + std::to_string(audio.music_old.sound)
             + " quake=" + std::format("{},{},{},{},{}", session.shake.envelope(session.now_ms), session.shake.offset.first, session.shake.offset.second,
                                         audio.quake_loop.sound, audio.quake_level)
             + " sfx=" + [&]() -> std::string {   // world sounds on: Sounds.txt index:owner:gain (left/right when split), p = paused
                   std::string playing;
                   for (const auto& sfx_channel : audio.sfx) {
                       ALint source_state = AL_STOPPED;
                       ALfloat gain = 0.f, right_gain = 0.f;
                       if (sfx_channel.src) { alGetSourcei(sfx_channel.src, AL_SOURCE_STATE, &source_state); alGetSourcef(sfx_channel.src, AL_GAIN, &gain); }
                       if (sfx_channel.right_src) alGetSourcef(sfx_channel.right_src, AL_GAIN, &right_gain);
                       if (source_state == AL_PLAYING || source_state == AL_PAUSED)
                           playing += std::format("{}{}:{}:{:.2f}{}{}", playing.empty() ? "" : ",", sfx_channel.sound, sfx_channel.owner, gain,
                                                  sfx_channel.right_src ? std::format("/{:.2f}", right_gain) : std::string(), source_state == AL_PAUSED ? "p" : "");
                   }
                   if (playing.empty()) return "-";
                   return playing;
               }()
             + "\nok\n";
    });
}

}  // namespace d2d::client
