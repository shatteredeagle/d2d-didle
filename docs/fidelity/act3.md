# Act 3 (Normal): monster fidelity, game.exe 1.14d against d2d

> Status: UNPROVEN leads plus some proven rows, dated 2026-12-06. Rows tagged UNPROVEN are not claims. Read the [README](README.md) for the tags. Nothing here is posted to upstream.

## State

Families audited: 34. Verdicts: DEVIATES 0, MATCH 10, UNTESTED 24 (updated 2026-12-22, see Updates). Families whose verdict is UNTESTED are UNPROVEN as a whole. Machine-readable chart: [data/act3-fidelity-chart.json](data/act3-fidelity-chart.json).

## Updates

### 2026-12-22

- **Shared AI Charge swing (`A2` vs `A1`) and `in_melee` `BaseId` resolution (`components/game/ai.cpp`, `FUN_005cf6b0` / `FUN_00622c40` / `FUN_00463860` / `FUN_00463900`, affecting `F15` Water Watcher `in_melee` and `F28` Serpent Magus Charge `A2`):** fixed upstream in PR #1213 (`5b4cdae8a`, merged 2026-12-22): resolves `BaseId` `0x49`/`0xd3`/`0x102`/`0x105` via `mon_bin` with bounds checks on `monster.type` and `target.monster->type` (`19` oracle cases in `tools/emu/ai_charge_melee_baseid.py`).
- **Shared player melee reach / target moving bonus (`components/game/fight/tick.cpp`, `FUN_00622c40` / `FUN_00622dc0` / `FUN_00463860` / `FUN_00463900`, affecting `F9` Hell Buzzard / Winged Nightmare and `F15` Water Watcher):** fixed upstream in PR #1212 (`b64a3a215`, merged 2026-12-22): bounds-checked `monster.type` / `actor->attack_mon` and `mon_bin` `0x102`/`0x105`/`0x6e` `BaseId` resolution, `WL`/`RN` moving reach, and `d2d::rules::melee_reach` in `in_reach()` (`36` oracle cases in `tools/emu/player_melee_reach.py`).
- **Act 3 AI rules and search-type batch (`components/game/ai/act3.cpp`, `30` oracle cases in `tools/emu/act3_ai_rules.py`):** fixed upstream in PR #1207 (`e979e43c4`, merged 2026-12-22):
  - **Hydra (`MonAI[86]`, `FUN_005e9e60`):** adds `.thinks_alone = true` (`search_type = 2`), so Mephisto's Hydra expires (`ai_state < frame`) and idles `10` frames when untargeted.
  - **F2 Flayer dart (`FetishBlowgun`, `MonAI[96]`, `FUN_005e1250`):** adds `Act3Ai::fetish_blowgun()` for AI command `14` (`0xe`) non-`gone` corpse tracking (matching `Act1Ai::fetish()`).
  - **Dark Wanderer (`MonAI[91]`, `FUN_005ea130` / `FUN_005bd0d0`):** clears `ai_state3 = 0` on `0 -> 1`, clears stale `next_path_type` / `next_path_steps` on `ai_state == 1`, clears `next_path_steps` on `ai_state == 2` retries with path type `7`, and idles `40` frames for any `ai_state` outside `{0, 1, 2}`.

### 2026-12-21

- **Act 3 search/prep batch (`F3`, `F15`, `F19`):** fixed upstream in PR #1188 (`654c3b817`, merged 2026-12-21; `42` oracle cases in `tools/emu/act3_search.py`):
  - **F3 Flayer Shaman (`FUN_005f99a0` corpse search):** `mon_bin` `0x8d`/`0x18c` translation + bounds checks and `!gone && mode == "DD"`.
  - **F15 Water Watcher Tentacle (`FUN_005f8f80` / `FUN_0058f0d0` / `FUN_00552f60`):** `!head.gone` instead of `head.alive() || head.mode == "DD"`.
  - **F19 Gloam Will-o'-Wisp (`FUN_005f3960` / `FUN_0065a6b0` / `FUN_0065ac70`):** act-subtile coordinates against `missile_rooms`, `!gone && mode != "DT" && mode != "DD"`, `mon_bin` `0x76` + bounds check, and `room_stamp` newest-first ordering.
  - All three stay `UNTESTED` (`UNPROVEN`).

### 2026-12-15

- **F5 Zakarum Priest (`FUN_005f7240`) / F32 High Council (`FUN_005e0430`) `heal_search`:** fixed upstream in PR #1110 (`44485bd8d`, merged 2026-12-15) for `FUN_0063ea40` `DT`/`DD` mode-only liveness (`!gone`), `FUN_00621f20` `life_fine() >> 8` whole-point percentage, and bounds-checked `mon_bin` `0xeb`/`0xee` + `other.type` lookups (`181` oracle cases in `tools/emu/act3_heal_search.py`). `F5` and `F32` stay `UNTESTED` (`UNPROVEN`).

### 2026-12-13

- **F5 Zakarum Priest (`ZakarumHeal`), F8 Horadrim Ancient (`Bestow`/`Resurrect2`), and F27 Giant Lamprey (`MagottDown`):** fixed upstream in PR #1079 (`fe70fb534`, merged 2026-12-13) for `256`ths fine-life `mul_div` heal math and `skill_unit` gating (`FUN_005cb300`, `FUN_005cc840`, `235` oracle cases in `tools/emu/monster_heals.py`), and in PR #1077 (`b4598267b`, merged 2026-12-13) for `FUN_005fd470`/`FUN_005ccb10` `0x3c01` `corpse_place` and `Resurrect2` cast-time checks (`494` oracle cases in `tools/emu/resurrect_place.py`). Rows stay `UNTESTED` (`UNPROVEN`) while remaining skill effects stay open.

### 2026-12-08

- **F9 Vulture AI (`special` search):** fixed upstream in PR #1011 (`bbd74710d`, merged 2026-12-08), 14/14 oracle cases (`tools/emu/vulture_vilemother_search.py`). `F9` stays `MATCH` (`proven`).
- **F5 Zakarum Priest (`special` teleport gate), F25 Tree Lurker (Leap gate), F28 Serpent Magus (Charge gate):** fixed upstream in PR #1012 (`5ff63d564`, merged 2026-12-08) to match `FUN_005fd470` (227/227 oracle cases in `tools/emu/skill_usable.py`). The priest never set `usable` before: its Teleport (skill 0xb8) now needs a non-town near room, an open 0x3c01 landing and a clear 0xc01 line at `target + (target - self) << (in_melee ? 2 : 0)`. `F5`, `F25` and `F28` stay `UNTESTED` (`UNPROVEN`) while skill effects remain open.

### 2026-12-07

- **F17 Mosquito (`special` D2 and `melee_roll` stamina drain): MATCH (V run).** Upstream commits `4a0de480b` / `07d4d619a` / `e6a1f340e` ported Mosquito `srvstfunc 55` / `srvdofunc 107` (`FUN_005cd910` / `FUN_005cda00`; 2,000 cases in `tools/emu/mosquito_bite.py`, issue #988), and `9baf321c1`..`ac114c90f` ported monster `El` drains (`4,000` cases in `tools/emu/monster_drain.py`). `F17` moves from `DEVIATES` to `MATCH` (`proven`).
- **F19 Gloam (`melee_roll` mana drain D3): `UNTESTED` (`UNPROVEN`).** Monster `El` mana drain fixed upstream (`9baf321c1`..`ac114c90f`, `4,000` cases in `tools/emu/monster_drain.py`); `melee_roll` moves from `D` to `M`, while `missiles_flight` / `special` stay `U?`.
- **F30 Dark Shape (`melee_roll` mana drain D3): MATCH (V run).** Monster `El` mana drain fixed upstream (`9baf321c1`..`ac114c90f`, `4,000` cases in `tools/emu/monster_drain.py`); `melee_roll` moves from `D` to `M` and `F30` moves from `DEVIATES` to `MATCH` (`proven`).
- **F3 Flayer Shaman (`special` corpse search):** fixed upstream in PR #999 (`64701aae7`, merged 2026-12-07) to require `align == 0` (`FUN_006259b0`) in `FUN_005f99a0` (verified by `tools/emu/fetish_shaman_search.py`). `F3` stays `UNTESTED` (`UNPROVEN`) while FetishInferno (`missiles_flight`) and raise outcome remain open.

### 2026-12-06

- **F1 Flayer line (`Fetish` AI): think MATCH (V run), family UNTESTED.** Upstream commit `70a2d11a6` fixed the target life input feed (`FUN_00621f20`). Fresh `Game.exe` replay (`mon_ais_act1.py`, seed `20261206`): `0 of 3,000` differ. `F1` moves from `DEVIATES` to `UNTESTED` (`UNPROVEN`) while its `special` layer (`SkeletonRaise`) stays open.

- **D4 / F12 Arach AI: think MATCH (V run).** The charge is a walk (`FUN_005ded40`, mode 2), not a run: the earlier row was the oracle's label. With Spider Lay at no unit, 0 of 3,000 cases differ after upstream PR #972, merged 2026-12-06. F12 is now UNTESTED, not DEVIATES: its melee and special layers are still open.
- **D1 / F3 FetishAura: no deviation (V read).** FetishAura is the Fetish Shamans' Skill2 (do 111, `FUN_005ce670`). The shaman's think `FUN_005f9a80` has one `FUN_005dead0` call (0x5f9b3a), which casts Skill1 (MonStats +0x170 / +0x180), and nothing else calls `FUN_005ce670`. So 1.14d never casts it, and d2d casting none matches. F3 is now UNTESTED, not DEVIATES.
- **D10 L12, the dying scan:** fixed upstream (PR #978, issue #974). The Fallen-family scan reads each near room's ring of its last four deaths.
- **D2 Mosquito (do 107, `FUN_005cda00`):** confirmed open (V read, 2026-12-06). d2d's Mosquito think casts Skill1, but nothing handles do 107, so those swings do nothing. game.exe strikes the target in reach (`FUN_00622c40`) and raises the mosquito's own life by calc3 (25) percent of the record's +8 (`FUN_00646ca0`, `FUN_00483360`, stat 6, capped at its max). Filed upstream as issue #988.

## Deviation table, one row per behaviour family

Layer cells: M matches, D deviates, U untested, - does not apply. A trailing `?` marks a cell that is UNPROVEN (untested, or backed only by an inference or an unverified tag).

| id | family | verdict | proof | stats | think | wake | melee_roll | cadence | missiles_flight | status_effects | regeneration | velocity | special | uniques_champions |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| F1 | Flayer, Soul Killer, Undead Flayer line (Fetish AI) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F2 | Flayer dart (Fetish Blowgun AI: fetishblow2 to 4) | MATCH | proven | M | M | M | M | U? | U? | M | M | M | U? | U? |
| F3 | Flayer Shaman, Soul Killer Shaman (Fetish Shaman AI) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | M | U? |
| F4 | Zakarumite, Faithful, Zealot (Zakarum Zealot AI) | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |
| F5 | Sexton, Cantor, Heirophant (Zakarum Priest AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | U? | M | M | M | U? | U? |
| F6 | Thorned Hulk, Bramble Hulk, Thrasher (Thorn Hulk AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | M | M | M | U? | U? |
| F7 | Preserved Dead, Cadaver (Mummy AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | M | M | M | U? | U? |
| F8 | Horadrim Ancient and the Horror skeletons it raises (Greater Mummy, Skeleton AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | U? | M | M | M | U? | U? |
| F9 | Hell Buzzard, Winged Nightmare (Vulture AI) | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |
| F10 | Cloud Stalker (Blood Hawk AI, plain unit) | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |
| F11 | Drowned Carcass (Zombie AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | M | M | M | - | U? |
| F12 | Poison Spinner, Flame Spider, Spider Magus (Arach AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | M | M | M | U? | U? |
| F13 | Fiend, Gloombat, Blood Diver (Bat Demon AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | M | M | M | - | U? |
| F14 | Hell Swarm (Swarm AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | M | M | M | U? | U? |
| F15 | Water Watcher limb and head (Tentacle, Tentacle Head AI) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | - | U? |
| F16 | Night Lord, Dark Lord, Blood Lord (Vampire AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | U? | M | M | M | U? | U? |
| F17 | Sucker, Feeder, Blood Wing (Mosquito AI) | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| F18 | Swamp Dweller, Bog Creature, Slime Prince (Frog Demon AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | U? | M | M | M | U? | U? |
| F19 | Gloam (Will-o-Wisp AI) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| F20 | Arrow traps (Trap-LeftArrow, Trap-RightArrow AI) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | - | U? |
| F21 | Jungle Hunter, Doom Ape, Temple Guard (Baboon AI) | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |
| F22 | Flesh Hunter (Corrupt Rogue AI) and Sarina's row | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |
| F23 | Flesh Archer (Corrupt Archer AI) | MATCH | proven | M | M | M | M | U? | U? | M | M | M | - | U? |
| F24 | Albino Roach (Scarab AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | M | M | M | U? | U? |
| F25 | Tree Lurker (Sand Leaper AI) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| F26 | Mauler (Pin Head AI) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F27 | Giant Lamprey (Sand Maggot AI) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| F28 | Serpent Magus (Claw Viper AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | M | M | M | U? | U? |
| F29 | Wailing Beast (Brute AI) | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |
| F30 | Dark Shape (Wraith AI) | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |
| F31 | Infidel (Sand Raider AI) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | M | M | M | U? | U? |
| F32 | High Council: Ismail Vilehand, Geleb Flamefinger, Bremm Sparkfist, Toorc Icefist, Wyand Voidfinger, Maffer Dragonhand (High Priest AI, Hydras) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| F33 | Mephisto (act boss, Durance of Hate 3) and the dummy spirit | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| F34 | Act 3 superuniques and champions: Web Mage the Burning, Witch Doctor Endugu, Stormtree, Sarina the Battlemaid, Icehawk Riftwing | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |

Evidence per cell (tag, count, note) is in the chart file.

## Source sections: deviations, ranked untested layers and work order

The sections below are adapted from our audit notes. Any table row that says U, I, untested or "to build" is UNPROVEN. Each closing step is the work order for that row, in rank order where a rank column exists.

### Answer in ten lines

1. **Class list (D):** 72 monster classes appear in game.exe's own Act 3 room population (Levels.txt ids 75 to 102; 57 are named in the Normal `mon` columns, the rest are minions, traps, the Water Watcher, the Council, Mephisto and his dummy spirit; 12 town and quest rows are excluded), in **34 behaviour families** (section 4).
2. **Stats match at unit level (V run, new):** game.exe's own population of the 28 Act 3 levels, 12 seeds, 31,466 units: 29,429 plain units show 0 differences in level, life range, experience, defence and the six resists against d2d's rows (`ms_spawn.py` vs `ms_d2d_test`; the 242,220 row cases of monster-stats-trace R1 already covered every row, S).
3. **Think matches for 33 of 37 AIs (V run, new):** 3,000 fresh game.exe cases per AI (seeds 20261206 and 20261207, 129,000 cases with the Wraith pace run) replayed through the head's `rules::mon_think`. 28 of the 37 are the first own run at the head of AIs that Act 3 uses and earlier traces covered at an older d2d (Mosquito, Thorn Hulk, Zakarum Zealot and Priest, Frog Demon, Fetish Shaman, Fetish Blowgun, Mephisto, High Priest, Hydra, Tentacle, Tentacle Head, the arrow traps, Vampire, Corrupt Archer, Baboon, Sand Raider, Claw Viper, Sand Leaper, Swarm, Scarab, Mummy, Greater Mummy, Pin Head, Vulture, Bat Demon, Sand Maggot) at the compared d2d build: **0 of 3,000 differ for every one**; Zombie, Blood Hawk, Brute, Corrupt Rogue and Skeleton (re-run on fresh seeds) are 0 as well.
4. **Three think deviations remain, all known from Act 1 (V run):** Arach 832 of 3,000 (charge is a run in game.exe, Spider Lay at no unit), Fetish 13 of 3,000 (one extra back-off ask), and one new input class: Will-o-Wisp 52 of 3,000, all at dance state 5 with word 3 equal to 0, which the dance never sets (I); with word 3 at 1 or more, 325 of 325 are equal.
5. **Cadence (V run, new):** the monster mode rate (`FUN_00623f50`) of the 68 Act 3 classes: 100,000 cases, **0 differ**. The get-hit length is class-free (S, 110,836 cases, 0 differ). Action frame (tables, D) and the fight loop stay U.
6. **Verdicts, 34 families: 8 MATCH, 6 DEVIATES, 20 UNTESTED** (section 4). Weighted by game.exe's own unit mix: MATCH 30.7 percent of units, DEVIATES 32.7, UNTESTED 36.6.
7. **Two new proven-by-read deviations, both on the busiest packs (V read of game.exe and of the head; effect I):** D1 the **Fetish Shaman's FetishAura** (do 111, `FUN_005ce670`) puts the state `fetishaura` (stat attackrate) on the monsters about it in game.exe; d2d has no do-function for it. The Flayer line, dart and shaman are 37.6 percent of Act 3 units. D2 the **Mosquito's skill** (do 107, `FUN_005cda00`) is a strike that heals the mosquito; d2d has no do-function 107, so the 40 percent of melee thinks that cast it do nothing.
8. **The El side parts of types mana, stamina and stun are dropped by d2d (V read, D3):** Dark Shape and Gloam (mana), Hell Swarm and Mosquito (stamina), the Thorn Hulk's 100 percent stun: 11.0 percent of units. 33.9 percent of units carry a numeric El side part whose roll was never differenced.
9. **No PR candidate** (section 9): D1 and D2 are read on both sides, but the existing harnesses have no case that exercises them (mismatches before > 0 must be shown by a differential; none exists yet). Arach is the one with a replay count; it was a candidate on a private branch in the Act 1 audit and does not reach 0.
10. **Bot findings B1..B4** (described, not changed, section 10). **Glossary:** no missing term.

### Deviation list (d2d head vs game.exe)

| id | game.exe rule | d2d head rule | tag | differential |
|---|---|---|---|---|
| D1 | FetishAura (do 111, `FUN_005ce670`): state `fetishaura` (stat attackrate) on the fetishes about the caster | no do-function; never cast | V read both; effect I (faster Flayer attacks in game.exe; **d2d EASIER**) | **yes, to build (~3 h)**: spawn the three fetish ranks and a shaman with `FUN_00555230` (the `d9_revive.py` pattern), call `FUN_005ce670`, read the state and the attackrate stat of each; oracle = states present (d2d: none); then the rate through `mode_rates.py` with that stat |
| D2 | Mosquito skill (do 107, `FUN_005cda00`): a strike plus life gain for the mosquito | no do-function 107: the 40 percent of melee thinks that choose Skill1 (aip4) do nothing | V read both; size I (d2d EASIER) | yes, to build (~3 h): call the function on a spawned mosquito and a player unit, record damage, hit mode and life gain; oracle = d2d: none |
| D3 | El side parts of type mana, stam, stun applied on a hit (stats written by `FUN_005a4f50`, applied by `FUN_0057aa60`; act2 c D1 read for mana) | typed as -2: mode and chance kept, no effect | V read d2d; V read game for mana (S), I for stam and stun | yes (existing method): `FUN_005a4f50` then `FUN_0057aa60` on a hit, rows Dark Shape, Gloam, Hell Swarm, Mosquito, Thorn Hulk; oracle = the hero's mana, stamina, stun stats. Also closes |
| D4 | Arach: charge is a run (`FUN_005ded40`), Spider Lay at no unit | walk plus state 2; Spider Lay at a unit | V run 832 of 3,000 | yes: this replay (`our emulator driver`, `our emulator driver`), fork branch a fork branch (101 residual on the Act 1 corpus, so not a PR) |
| D5 | Fetish: one fewer back-off ask in 13 cases | one more ask | V run 13 of 3,000 | yes: same replay; effect 0.4 percent of Fetish thinks |
| D6 | Will-o-Wisp state 5 word 3 = 0: wander | stand or end of dance | V run 52 of 3,000 at an unreachable input | yes; **none** for reachable inputs (325 of 325 equal) |
| D7 | Council and Mephisto skills (Hydra, ZakarumHeal, Prime Lightning, Prime Bolt, Prime Poison Nova, Mephisto missile, Frost Nova, Blizzard): records, levels, rates | read on the d2d side (`ai.cpp` 2814, 144 path, 22 nova, 99 poison nova) | U | yes, to build: `mm_launch.py` bring-up with these rows (the launch table is the 49-row Q4 table); needs the Durance or Travincal scene |
| D8 | L6 flight, aim, collision of every shooter (Blowgun 12.2 percent, wisps, frogs, vampires, cantors, tentacle heads, traps) | engine in `fight/` | U | to build (Act 1 item 3) |
| D9 | L7 action frame and fight loop; L10 hit recovery gate | `npc_timing` | U (rate V run) | to build (Act 1 item 2) |
| D10 | L12 room list reach for rally, dying scan, corpse search (Flayer packs, Fetish raise) | cell radius | U | to build (Act 1 item 4) |
| D11 | Act 3 family mods and unique runtime effects (mummy corpse cloud, scarab buglightning) | read, same shape | U (S act2 d) | to build |
| D12 | Mephisto block gate | head state not read | S, U | the decomp43 differential exists (`mb_block.py`) |

### Ranking of the open layers by expected effect on Act 3 kills

Shares are of game.exe's own unit mix (V run); effect size is I.

| rank | item | why | closing step |
|---|---|---|---|
| 1 | D1 FetishAura plus L7 fight loop | the Flayer line, dart and shaman are 37.6 percent of units; an attack-rate buff on the pack is a straight damage multiplier on the hero and d2d lacks it | build the `FUN_005ce670` differential (section 8), then the fight-loop cadence run (Act 1 item 2) |
| 2 | L6 missile flight and the Act 3 records (blowgun 12.2 percent, 31.3 percent of units shoot) | the dart is the most common ranged attacker of Normal Act 3; flight and records beyond the 49 rows are U | extend `mm_launch.py` rows (`monsterlight`, `fetishinferno1`, `frogfire`, `frogpois`, `tentaclegoo`, the trap spikes) and the Act 1 flight item |
| 3 | D3: El side parts | 33.9 percent of units carry a numeric side part; 11.0 percent carry a type d2d drops (mana, stamina, stun) | one differential on `FUN_005a4f50` and `FUN_0057aa60` (D3) |
| 4 | D2 Mosquito, Mauler Smite, Albino Roach Jab, Tree Lurker Leap, Sand Raider Fire Hit | skill effects with no value comparison (4 to 5 percent of units) | per-skill do-function runs |
| 5 | L12 pack scan reach and L9 path in Kurast | Flayer rally; Kurast streets and Travincal crowds | Act 1 items 4 and 7 |
| 6 | Mephisto and Council skill records (D7) | one boss row and six uniques decide the act gate; the think is equal, the spells are U | `mm_launch.py` bring-up in Durance 3 |
| 7 | d2d's Act 3 population and layout against the 31,466 units (L13) | the outdoor generator is "0 verified of 102" | per-room d2d spawn compare |

