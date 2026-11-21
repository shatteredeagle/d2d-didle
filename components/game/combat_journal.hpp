// SPDX-License-Identifier: GPL-3.0-or-later
// The combat journal of the lab patch set (the d.idle fork only): a bounded ring of the last combat events
// (cast, refusal, hit, miss, block, kill, damage to the hero, missile hit) for the read verb `debug combatlog`
// (docs/control_channel.md). Recording is OFF unless `--read-combat` (or `--lab-verbs`) set `enabled`; with it off
// `note` costs one relaxed atomic load. The journal never feeds back into the game: nothing reads it but the verb.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

namespace d2d::game {

struct CombatEvent {
    enum class Kind : std::uint8_t { cast, refuse, hit, miss, block, kill, hurt, missile_hit };
    std::uint64_t seq = 0;
    std::uint32_t tick = 0;          // game clock in 40 ms frames (now_ms / 40)
    Kind kind = Kind::hit;
    int source = -1;                 // the unit that dealt it (hero unit id, monster id, pet id), -1 unknown
    int target = -1;                 // the unit that took it, -1 none
    int skill = -1;                  // Skills.txt id, -1 none (a plain swing, a monster's blow)
    int amount = 0;                  // damage in whole life points (hit, hurt), mana paid (cast), refusal status (refuse), -1 n/a
    int detail = 0;                  // hit/kill: target life left after; hurt: blows landed; kill: 1 the player's credit; refuse: unused
    bool by_hero = false;            // the hero (not a monster, pet or merc) is the source
};

class CombatJournal {
public:
    static constexpr std::size_t kCapacity = 1024;
    static void set_enabled(bool on) { enabled_.store(on, std::memory_order_relaxed); }
    [[nodiscard]] static bool enabled() { return enabled_.load(std::memory_order_relaxed); }

    void note(std::uint32_t now_ms, CombatEvent::Kind kind, int source, int target, int skill, int amount, int detail = 0, bool by_hero = false) {
        if (!enabled()) return;
        events_.push_back({ ++seq_, now_ms / 40, kind, source, target, skill, amount, detail, by_hero });
        if (events_.size() > kCapacity) events_.pop_front();
    }
    // The last `n` events, oldest first.
    [[nodiscard]] std::vector<CombatEvent> last(std::size_t n) const {
        const std::size_t take = n < events_.size() ? n : events_.size();
        return { events_.end() - std::ptrdiff_t(take), events_.end() };
    }
    [[nodiscard]] std::uint64_t total() const { return seq_; }
    // The World sets it each tick, for the sites that have no `now_ms` in reach (Fight::pay).
    std::uint32_t clock = 0;

private:
    inline static std::atomic<bool> enabled_{ false };
    std::deque<CombatEvent> events_;
    std::uint64_t seq_ = 0;
};

}  // namespace d2d::game
