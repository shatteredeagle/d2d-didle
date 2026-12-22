# Act 4 (Normal): monster fidelity, game.exe 1.14d against d2d

> Status: UNPROVEN leads plus some proven rows, dated 2026-12-06. Rows tagged UNPROVEN are not claims. Read the [README](README.md) for the tags. Nothing here is posted to upstream.

## State

Families audited: 20. Verdicts: DEVIATES 0, MATCH 4, UNTESTED 16 (updated 2026-12-22, see Updates). Families whose verdict is UNTESTED are UNPROVEN as a whole. Machine-readable chart: [data/act4-fidelity-chart.json](data/act4-fidelity-chart.json).

## Updates

### 2026-12-22

- **Shared deaths/boss hooks liveness order, `mon_bin` `BaseId`, and type bounds (`components/game/fight/deaths.cpp`, `FUN_005a3aa0` / `FUN_005541b0` / `FUN_005a3e70` / `FUN_005a2cc0` / `FUN_005b21b0` / `FUN_0063e940`, affecting `A4B2` Diablo Bone Prison `partydead`):** fixed upstream in PR #1215 (`d8776f270`, merged 2026-12-22): uses `mode_live()` for `partydead` sibling kills and `killself` liveness-before-uninterruptable, plus `mon_bin` `BaseId` translation for `family_mods` (`36` oracle cases in `tools/emu/deaths_boss_hooks.py`).
- **`A4B2` Diablo (`FUN_005e8f20` / `FUN_005e8530`) and Act 5 Baal / BaalClone (`FUN_005fbdd0` / `FUN_005fbb00`) target chooser batch (`components/game/ai/act4.cpp`):** fixed upstream in PR #1202 (`fffbf9de1`, merged 2026-12-22): `eval_chooser()` called in `chooser()` (surviving `ai.cpp:1686`'s reset), `MonStats.threat > 1` / valid class gate for pets and monsters (`players_looked` still counts them), Baal/BaalClone `point = nullptr`, per-player `< 0x3fc` (hireling follows owner), mode-only monster liveness, neutral fallback `top_score`, and `target_player = !pet && !monster` (`41` oracle cases in `tools/emu/diablo_baal_chooser.py`). `A4B2` stays `UNTESTED` (`UNPROVEN`).

### 2026-12-21

- **`A4F2` Vile Mother & `A4B2` Diablo Bone Prison dry run:** fixed upstream in PR #1190 (`632b5c321`, merged 2026-12-21; `20` oracle cases in `tools/emu/ai_liveness_misc.py`) for `FUN_005fa010` -> `FUN_005dce10` -> `FUN_005541b0` mode-only liveness and `Act4Ai::chooser` `mon_bin[0x154..0x157]` translation + `mon_npc` bounds check. Both stay `UNTESTED` (`UNPROVEN`).

### 2026-12-20

- **`A4F4` Regurgitator (`FUN_005fa690`) & `A4F7` Oblivion Knight (`FUN_005fae40`) searches:** fixed upstream in PR #1114 (`2a3770595`, merged 2026-12-16) for `MonStats2.soft`, `DT`/`DD` mode-only liveness, `!gone`, and `mon_bin[0x136]` / `other.type` bounds (`174` oracle cases in `tools/emu/act4_search.py`). Both stay `UNTESTED` (`UNPROVEN`).

### 2026-12-13

- **A4F2 Vile Mother (`nest_spot_free`):** fixed upstream in PR #1075 (`841480c36`, merged 2026-12-13) for `FUN_005fd350` collision masks (`0x3c01`) and bounds-checked `mon_bin` `BaseId` lookups (`0x12a`). `A4F2` stays `UNTESTED` (`UNPROVEN`).
- **A4F7 Oblivion Knight (`Bestow`) and A4F12 World Killer (`MagottDown`):** fixed upstream in PR #1079 (`fe70fb534`, merged 2026-12-13) for `256`ths fine-life `mul_div` heal math and `skill_unit` gating (`FUN_005cb300`, `FUN_005cc840`, `235` oracle cases in `tools/emu/monster_heals.py`). Rows stay `UNTESTED` (`UNPROVEN`) while remaining skill effects stay open.

### 2026-12-12

- **In progress (Claude Code, 2026-12-12):** A4F8 Megademon line, the Inferno breath's schedule: DEVIATES found (V run, `tools/emu/breath_schedule.py`: the end from the cast's start `FUN_005cc240`, flames before the check, the mode held to the end + InfernoLen `FUN_005cc3b0`); fix in upstream PR #1066 (open). Row unchanged until it merges.

### 2026-12-08

- **A4F2 Vile Mother line (`special` young count and align gate):** fixed upstream in PR #1011 (`bbd74710d`, merged 2026-12-08): `align == 0` gate and near-order young count (`FUN_005fa010`, 14/14 oracle cases in `tools/emu/vulture_vilemother_search.py`). `A4F2` stays `UNTESTED` (`UNPROVEN`) while the lay/hatch effects remain open.
- **A4F1 Razor Pit Demon (Leap gate):** fixed upstream in PR #1012 (`5ff63d564`, merged 2026-12-08) via `FUN_005fd470` (see Act 2 `A2A-D7`). `A4F1` stays `UNTESTED` (`UNPROVEN`).

### 2026-12-07

- **A4B2 Diablo (think, D1): `UNTESTED` (`UNPROVEN`), think `MATCH` (`V run`).** Fixed upstream in PR #994 (`39b189c60` / `8caf3f3e6`, merged 2026-12-07) for `FUN_005e8810` difficulty gate `+0xc`, null target unit (`005e93b5..005e93cf`), and act 15 portal-prison `(0, id, 2)` args (`005e9655`). `A4B2` moves from `DEVIATES` to `UNTESTED` (`UNPROVEN`) while Diablo's skill effects, missile flight, and cadence stay open.
- **A4F2 Vile Mother line (`special` young scan):** fixed upstream in PR #996 (`ce498c64e`, merged 2026-12-07) to use `FUN_005dc380` `near_distance` (18/18 oracle cases in `tools/emu/ai_near_search.py`). `A4F2` stays `UNTESTED` (`UNPROVEN`) while Nest outcomes remain open.
- **A4F4 Regurgitator & A4F7 Oblivion Knight (`special` unit searches):** fixed upstream in PR #1003 (`55bea5778`, merged 2026-12-07) to enforce `align == 0` with `<=` tie updates in `near_order` (`FUN_005fa690`) and `BaseId == 0x136`, `friends()`, `align == 0`, `near_order`, `< 2500` (`FUN_005fae40`; 12/12 oracle cases in `tools/emu/act4_search.py`). `A4F4` and `A4F7` stay `UNTESTED` (`UNPROVEN`) while skill effects remain open.

## Deviation table, one row per behaviour family

Layer cells: M matches, D deviates, U untested, - does not apply. A trailing `?` marks a cell that is UNPROVEN (untested, or backed only by an inference or an unverified tag).

| id | family | verdict | proof | stats | think | wake | melee_roll | cadence | missiles_flight | status_effects | regeneration | velocity | special | uniques_champions |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| A4F1 | Razor Pit Demon (sandleaper5) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| A4F2 | Vile Mother line (vilemother1-3) with her Vile Dog young (vilechild1-3) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| A4F3 | Finger Mage line: Groper, Strangler, Storm Caster (fingermage1-3) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4F4 | Regurgitator line: Corpulent, Corpse Spitter, Maw Fiend (regurgitator1-3) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4F5 | Doom Knight (doomknight1) | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| A4F6 | Abyss Knight (doomknight2) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4F7 | Oblivion Knight (doomknight3; also the minion class doomknight1) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4F8 | Megademon line: Balrog, Pit Lord, Venom Lord (megademon1-3) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4F9 | Burning Soul (willowisp3) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4F10 | Damned (bighead5) | MATCH | proven | M | M | M | M | U? | U? | M | M | M | M | U? |
| A4F11 | Dark Familiar (batdemon5) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| A4F12 | World Killer (sandmaggot5) with eggs and young (maggotegg5, maggotbaby5) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4F13 | Urdar (blunderbore4, PinHead AI) | MATCH | proven | M | M | M | M | U? | - | M | M | M | U? | U? |
| A4F14 | Trapped Soul (trappedsoul1, trappedsoul2) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| A4F15 | Hell Meteor (hellmeteor, River of Flame) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4B1 | Izual (izual, Plains of Despair; quest boss) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4B2 | Diablo (diablo, Chaos Sanctuary; act boss) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4B3 | Hephasto the Armorer (superunique 41, class hephasto, Smith AI; River of Flame) | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| A4B4 | Chaos Sanctuary seal bosses: Grand Vizier of Chaos (fingermage3), Lord De Seis (doomknight3), Infector of Souls (megademon3) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A4B5 | Act 4 field superuniques: Winged Death (megademon3), The Tormentor (willowisp3), Taintbreeder (vilemother2), Riftwraith the Cannibal (regurgitator2) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |

Evidence per cell (tag, count, note) is in the chart file.

## Source sections: deviations, ranked untested layers and work order

The sections below are adapted from our audit notes. Any table row that says U, I, untested or "to build" is UNPROVEN. Each closing step is the work order for that row, in rank order where a rank column exists.

### Answer in ten lines

1. **Class list (D):** the Act 4 Normal `mon` columns of Levels.txt (Act byte 3: Outer Steppes 104, Plains of Despair 105, City of the Damned 106, River of Flame 107, Chaos Sanctuary 108; levels in the file are named Mesa 1 to 3, Lava 1, Diablo 1) name 20 monster ids (megademon1 Balrog is in the uniques columns only); the room fill adds Trapped Souls, the Hell Meteor, Izual, Hephasto and the Malachai NPC. They fall into **15 plain families** and **5 boss groups** (20 chart rows, section 4).
2. **Population (V run, this run):** game.exe's own room fill of the five levels, 6 seeds, Normal: 194, 194, 227, 234 and 199 units per seed; the Doom Knight is 17.4 percent of all units, the Venom Lord 9.4, Bighead (Damned) 5.3, the three Regurgitators 10.6, Finger Mages 9.7, Vile Mothers 10.2, Megademon 13.8 (Venom Lord plus Pit Lord), Abyss and Oblivion Knights 7.1 together (section 3).
3. **Stats MATCH (V run, this run):** 6,124 real plain units of the room fill: level, life range, experience, defence and six resists, 0 differ against the head's rows (`our emulator driver`); all 734 rows x 3 difficulties x levels 1 to 110 were already 0 differ (S monster-stats-trace R1).
4. **Think MATCH for 19 of 20 Act 4 AIs (V run, this run):** 66,000 fresh game.exe cases (60,000 Act 4 cases, 3,000 Minion, an Act 5 AI, and 3,000 unrestricted Will-O-Wisp scenes; seeds 20261206 to 20261209), replayed through the head's own `rules::mon_think`: 0 differ for Sand Leaper, Vile Mother, Vile Dog, Finger Mage, Regurgitator, Doom, Abyss and Oblivion Knight, Megademon, Will-O-Wisp (reachable states), Bat Demon, Sand Maggot, Maggot Egg, Maggot Larva, Pin Head, Izual, Smith (Hephasto), Trapped Soul and Hell Meteor.
5. **One deviation (D1, V run):** Diablo's think: **72 of 3,000** cases differ (act 4 cast with no unit, act 15 unit fields); same signature as covmonai2 D4 / D5 (V run, seed 20261105, 61 of 3,000), which stay open.
6. **Cadence (V run, this run):** the animation rate of every Act 4 class in every mode, game.exe `FUN_00623f50` against `rules::monster_mode_rate`: 34,587 cases over 32 rows (at least 1,022 per row, seed 20261210) and two more seeds (13,052 and 23,896 cases), 0 differ in all three. The action frame inside a mode is the same tables (D); the fight loop stays U.
7. **The risk that remains is in the casters and the pack, not in the rules:** the outcome of every Act 4 skill (Inferno, Bone Spirit and Armor, Decrepify, Bestow, curse cast, finger-mage spider, corpse eat, nest, leap, maggot lay, Diablo's seven, Izual's Frost Nova) and the missile flight and damage records behind them were never run in game.exe (section 6 ranks them). Those families are about 62 percent of the Act 4 units.
8. **Verdicts: 20 rows, 4 MATCH, 1 DEVIATES (Diablo), 15 UNTESTED** (section 4). MATCH: Doom Knight, Damned, Urdar and Hephasto (their only open layers are the shared ones).
9. **Bot finding (B1):** `internal/combat/rules.go:74-78` treats every Finger Mage as lightning immune and forbids melee; in Normal and Nightmare the rows carry lightning resist 40 / 50 / 60 and 50 / 60 / 75 (D); only Hell is 100.
10. **No PR candidate:** D1 is a deviation in a boss think that has no after-fix run; no fork branch was made (section 9).

### Deviations and open layers ranked by expected effect on Act 4 kills

Deviation list for d2d vs game.exe at the head:

| id | game.exe | d2d head | tag | differential |
|---|---|---|---|---|
| D1 | Diablo think, a pending Skill1 cast (state 5, or act 4 `S4`) with the target gone casts with the unit argument of `FUN_005dead0` = the current target, null (`0x5e93b5` to `0x5e93cf`); act 15 (Skill7 at the player's command unit, `0x5e9655`) passes the unit as (id, type 2) | `cast(0)` with the default unit `target` (monsters.hpp:3009); act 15 drops the unit (monsters.hpp:3032) | V run: 72 of 3,000 (this run, seed 20261206); the signature (cast with unit none, act 15 unit fields) is covmonai2 D4 / D5 (V run 61 of 3,000, S); the rest of the 72 is not isolated (I). Effect on play: U (what `ai.cpp` does with the unit on a lay or a prison) | yes: `our emulator driver` + `our emulator driver` (a few minutes) |
| D2 | not a deviation: Will-O-Wisp 47 of 3,000 differ on unrestricted scenes, all in the dance state 5..12 with word 3 = 0, which the think never writes | table holds `{0, 0}` there | V run both ways (47 unrestricted, 0 of 3,000 restricted, seed 20261208); the reachability is I (S covmonai2 finding 4) | yes (same, `A4_WISP_REACHABLE=1`) |

Open layers ranked by expected effect on Act 4 Normal kills (share of units x how much a wrong rule moves the fight; the direction is unknown for all of them, I):

| rank | layer / family | why | closing step (generator input, docs only) |
|---|---|---|---|
| 1 | **Inferno of the Venom and Pit Lord** (A4F8, 13.8 % of units, the Venom Lord is the second largest class) | the only Act 4 caster that fires on a fixed cadence from range 30; fire damage record and flames never run | emulator: run the srvdofunc 95 breath (`FUN_005cc4e0`) on a caster row with a target at 3 distances, read the missile ids and the damage record (`FUN_005a89a0`), the burning state; oracle = d2d `kMonsterBreath` and `row_damage` (`deaths.cpp:356`; the missile level is the first thing to compare); inputs: class megademon2 / 3, difficulty 0, level 27 / 30, target resist 0 / 50 / 100 |
| 2 | **Abyss and Oblivion Knight casts** (A4F6 and A4F7, 7.1 %, all kill-first targets in the bot) | poison missile, Bone Spirit and Armor, Decrepify slow (changes how a bot outwalks them), Bestow heal (changes kill time), random curse | emulator: `FUN_005cdfb0`, `FUN_005c9480` (armor), `FUN_005ce2b0` (curse draw on the unit seed), `FUN_005cc840`; oracle = d2d the same functions; read the target's states and the missile records |
| 3 | **Corpse, nest and spider** (A4F2, A4F3, A4F4, 30.5 % together) | young count and rate (Vile Mother), heal from eaten corpses (Regurgitator), the spider cast and its curse state (Finger Mage); all three have inputs fed by `act4.cpp` | emulator: `FUN_005f9e30` lay search, `FUN_005cbe00` Nest start, `FUN_005cdc10` eat, `FUN_005ccfa0` spider on populated rooms; oracle = the units and states each leaves; compare with the head's `act4.cpp` feed |
| 4 | **Missile flight and records of Act 4 rows** (L5, L6: fingermagespider, undeadmissile1, monbonespirit, megademoninferno, bighead5, goospit5, chainlightning) | a monster missile that flies a quarter-turn off or stops at a wall changes the hit rate on the hero | emulator: `FUN_0064a930` family per missile row at fixed start, target and wall; oracle = d2d `missile_flight.hpp`; the Act 1 recipe (section 10 there) with the Act 4 rows |
| 5 | **Pack integration and crowd** (L9, L12; 194 to 234 units per level) | rally, corpse search and doorway crowding decide how many arrive at once; Act 4 packs are the largest of Acts 1 to 4 per room | extend the `mon-wake` harness as in the Act 1 open item 4 |
| 6 | **Think input feed** (L15) | the replay proves the think, `act4.cpp` builds the inputs from the d2d world | emulator: run the same scene through game.exe's input helpers (`FUN_00552f60`, `FUN_005f9e30`) and through `act4.cpp` with equal worlds |
| 7 | **Diablo's skills and Chaos Sanctuary spawn** (A4B2, A4B4) | one fight, but it is the gate fight; seals and spawn are object-triggered | D1 differential plus the seven do-functions; seal-open event on the game side |
| 8 | **Population on the d2d side** (L13) | game side now known; the unit level mix per level (24 / 26 / 30 in Outer Steppes) and unique counts could differ | run d2d's room fill for ids 104 to 108 and compare class counts and levels per seed (the method, spawn-density-trace.md) |
| 9 | **Leap, maggot lay, bat flight, Smite** (A4F1, A4F11, A4F12, A4F13; 14 %) | smaller; the Act 2 charts carry the same items | the Act 2 open items |
| 10 | **Cadence and hit recovery** (L7, L10) | as in Act 1: the largest single uncertainty on every family | Act 1 item 2 (`our emulator driver` family) |

