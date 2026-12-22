# Act 5 (Normal, Lord of Destruction): monster fidelity, game.exe 1.14d against d2d

> Status: UNPROVEN leads plus some proven rows, dated 2026-12-06. Rows tagged UNPROVEN are not claims. Read the [README](README.md) for the tags. Nothing here is posted to upstream.

## State

Families audited: 21. Verdicts: MATCH 5, UNTESTED 16 (updated 2026-12-22, see Updates). Families whose verdict is UNTESTED are UNPROVEN as a whole. Machine-readable chart: [data/act5-fidelity-chart.json](data/act5-fidelity-chart.json).

## Updates

### 2026-12-22

- **Shared `Fight::land` PMH `mon_bin` uber exclusion (`0x2c0..0x2c5` / `704..709`), mode-only liveness, and type bounds (`components/game/fight/strike.cpp`, `FUN_0057d810` / `FUN_005c61e0` / `FUN_005541b0`, affecting Uber Tristram PMH and all acts' Life Tap / merc leech / `struck_event` / `switch_ai`):** fixed upstream in PR #1216 (`2f27ec26b`, merged 2026-12-22): bounds-checks `monster_index` and `target.type`, clamps `difficulty`, translates PMH `target.type` through `mon_bin`, and uses mode-only liveness (`22` oracle cases in `tools/emu/strike_land_hooks.py`).
- **Shared deaths/boss hooks liveness order, `mon_bin` `BaseId`, and type bounds (`components/game/fight/deaths.cpp`, `FUN_005a3aa0` / `FUN_005541b0` / `FUN_005a3e70` / `FUN_005a2cc0` / `FUN_005b21b0` / `FUN_0063e940`, affecting `F1` Reanimated Horde `ai_after_death`, `F5` Frenzied Ice Spawn `suicideminion`, `F10` Frozen Horror `shatter`, and `F17` Ancients `questcomplete`):** fixed upstream in PR #1215 (`d8776f270`, merged 2026-12-22): translates `family_mods` `BaseId` through `mon_bin` (`Expansion` row shift), uses `!gone && GH` for `suicideminion`, and bounds-checks `suicide_blast` (`36` oracle cases in `tools/emu/deaths_boss_hooks.py`).
- **Nihlathak `kMinionSpawner` spawn guard and shared AI `BaseId` resolution (`components/game/ai.cpp`, `FUN_005cf6b0` / `FUN_00622c40` / `FUN_00463860` / `FUN_00463900`, affecting `F18` Nihlathak):** fixed upstream in PR #1213 (`5b4cdae8a`, merged 2026-12-22): bounds-checks `mon_bin[0x1c5]`, `monsters.types`, and `mon_npc` before spawning Nihlathak's minion (`19` oracle cases in `tools/emu/ai_charge_melee_baseid.py`).
- **`F19` `BaalThrone` (`FUN_005ef320`) and `BaalToStairs` (`FUN_005ef620` / `FUN_005ef5e0`, `components/game/ai/act5.cpp`):** fixed upstream in PR #1203 (`4deeab182`, merged 2026-12-22): `frame < ai_state3` wait clamped to `idle(1)`, `Skill1 > 0` / null target / self `aurastate` / target `auratargetstate` checks without RNG roll, `SuperUnique` `61 + wave` missing/bad-class guard, `BaalToStairs` near-room search over object `563` using `unit_range` (`FUN_006416d0`) for both `<= 25` and `< aip1`, and `MonAI` search types (`Wussie` 2, `BaalThrone` 2, `BaalToStairs` 1; `34` oracle cases in `tools/emu/baal_throne_stairs.py`). `F19` stays `UNTESTED` (`UNPROVEN`).
- **`F19` Baal / BaalClone (`FUN_005fbdd0` / `FUN_005fbb00` / `FUN_005fcfe0` / `FUN_005fd210`, shared `components/game/ai/act4.cpp`):** fixed upstream in PR #1202 (`fffbf9de1`, merged 2026-12-22): `eval_chooser()` survives `ai.cpp:1686`'s reset, `MonStats.threat > 1` / valid class gate, `point = nullptr` (no `+100` bonus), per-player `< 0x3fc`, mode-only monster liveness, neutral fallback `top_score`, and `target_player = !pet && !monster` (`41` oracle cases in `tools/emu/diablo_baal_chooser.py`). `F19` stays `UNTESTED` (`UNPROVEN`).

### 2026-12-21

- **`F19` Baal Vile Effigy / Tentacle (`ThinkCtx::baal_rider`):** fixed upstream in PR #1190 (`632b5c321`, merged 2026-12-21; `20` oracle cases in `tools/emu/ai_liveness_misc.py`) for `FUN_005ef820` -> `FUN_00552fd0` -> `FUN_005541b0` mode-only liveness + `other.type` bounds check. `F19` stays `UNTESTED` (`UNPROVEN`).
- **Act 5 search/liveness batch (`components/game/ai/act5.cpp`, `F2`, `F9`, `F18`, `F19`, `F21`):** fixed upstream in PR #1189 (`1aab93a2a`, merged 2026-12-21; `44` oracle cases in `tools/emu/act5_search_liveness.py`):
  - **F18 Nihlathak (`FUN_0056e390` -> `FUN_0056e370` -> `FUN_00645680`, `FUN_004638a0`, `FUN_0065aa40`):** `!gone && mode == "DD"` and bounds-checked `other.type` before reading `.corpse_sel`.
  - **F21 Minion Spawner (`FUN_005e2b70` -> `FUN_0063ea40`), F2 Siege Beast / F21 Barricade Tower (`FUN_005e1720`, `FUN_00552fd0`, `FUN_005541b0`), F9 Imp (`FUN_005e2ff0`, `FUN_005e2d80`, `FUN_00552f60`, `FUN_005541b0`), and F19 BaalThrone (`FUN_005dc870` -> `FUN_005541b0`):** mode-only `DT`/`DD` liveness, `!gone` bound/mount hash lookups, empty-`mon_bin` fallback, and bounds-checked `mon_bin[0x1ec + k]`/`types` access in `Act5Ai::imp()`.
  - All five stay `UNTESTED` (`UNPROVEN`).

### 2026-12-20

- **Shared `FUN_00621f20` monster/pet life percentage (`Monster::life_pct()`, affecting `F6`/`F7` Succubus `self_life_pct` and 9 call sites):** fixed upstream in PR #1113 (`7de94088f`, merged 2026-12-16) to compute `(life_fine() >> 8) * 100 / (max_life_fine() >> 8)` (`max_hp <= 0 -> 0`, `184` oracle cases in `tools/emu/monster_life_pct.py`). `F6` and `F7` stay `UNTESTED` (`UNPROVEN`).

### 2026-12-15

- **F21 Minion Spawner / Evil Hut (`ObjectRooms::fits`, `FUN_005fd350`):** fixed upstream in PR #1091 (`d19b608b1`, merged 2026-12-15) for bounds-checked `game_data.mon_bin` lookup of `{ 0xce, 0xe4, 0x14e, 0x210 }` (`529` on LoD vs `528`) with mask `0x3c01` (`98` `FUN_005b2a00` oracle cases). `F21` stays `UNTESTED` (`UNPROVEN`).
- **F21 Act 5 Barbarians (`Monster::is_hireling` & `Monster::crush_divisor()`, `FUN_0063ee90`):** fixed upstream in PR #1090 (`d4194157f`, merged 2026-12-15) for bounds-checked `game_data.mon_bin` lookup of `{ 0x10f, 0x152, 0x167, 0x230, 0x231 }` and `--crush` `mon_bin` translation. `F21` stays `UNTESTED` (`UNPROVEN`).
- **F13 Putrid Defiler (`Impregnate` death painworm spawn, `FUN_005d21b0` -> `FUN_005b2490` -> `FUN_0063ec70`):** fixed upstream in PR #1095 (`500761d6f`, merged 2026-12-15) for skill/summon/mode fallback, case-insensitive `monsters.row(...)`, `kMonModes` validation, `mon_bin[0x227]` bounds check, `summode` `std::string_view` lifetime, and `level_monster` `BaseId` chain walk (`167` oracle cases). `F13` stays `UNTESTED` (`UNPROVEN`).
- **F8 Overseer / F18 Nihlathak (`FUN_005e26d0` `minion_search` & Overseer `Bestow` aim):** fixed upstream in PR #1109 (`5de9ee5b1`, merged 2026-12-15) for bounds-checked `mon_bin[0x1c5]` / `other.type`, `FUN_0063ea40` `DT`/`DD` mode-only liveness (`!gone`), `FUN_00621f20` `life_fine() >> 8` whole-point percentage, and Overseer `ThinkUnit::kin` aiming (`194` oracle cases). `F8` and `F18` stay `UNTESTED` (`UNPROVEN`).

### 2026-12-14

- **F8 Overseer / F5 Frenzied Ice Spawn (`OverseerWhip` `srvdofunc 131`):** fixed upstream in PR #1082 (`a7bb09422`, merged 2026-12-14) for `mon_bin[0x1c5]` base check, `NextInClass` tier walk by `trans_lvl` (`FUN_006510c0`, `FUN_0054da60`), `ai_toggle(15)` + `special == 15` (`SuicideMinion`, `FUN_005e1d30`) dispatch, `sumumod`, non-fallback on morph, and `summode` `std::string_view` lifetime (`216` oracle cases). `F5` and `F8` stay `UNTESTED` (`UNPROVEN`).
- **F2 Siege Beast / F9 Imp / F21 Barricade Tower (`ImpTeleport` `srvdofunc 129`):** fixed upstream in PR #1085 (`16af76d7d`, merged 2026-12-14) for `mon_bin` `BaseId` lookups (`0x1ec`, `0x1b3`, `0x1b9`), `aurastate` and alive/`!DT`/`!DD` mount gates, `life_fine() >> 8` `< 10%` dismount death check (`FUN_00621f20`), orphaned `riding` dismount across level seams, and `0x1c09` fallback (`205` oracle cases). `F2`, `F9`, and `F21` stay `UNTESTED` (`UNPROVEN`).
- **F19 / F20 Teleportation MonUMod 26 (`teleport_mod`):** fixed upstream in PR #1087 (`a34381936`, merged 2026-12-14) for `mon_bin` `BaseId` lookups (`0xa`, `0x159`, `0x22d`), `life_fine() >> 8` `< 30%` threshold (`FUN_00621f20`), `is_town` check, and `level << 8` `heal_fine` clamp (`199` oracle cases). `F19` and `F20` stay `UNTESTED` (`UNPROVEN`).

### 2026-12-13

- **F21 Minion Spawner / Evil Hut (`nest_spot_free`):** fixed upstream in PR #1075 (`841480c36`, merged 2026-12-13) for `FUN_005fd350` `0x3c01` collision mask and bounds-checked `mon_bin[0x210]` lookup in `nest_spot_free` (`ai.cpp`). `F21` stays `UNTESTED` (`UNPROVEN`).

### 2026-12-08

- **F13 Putrid Defiler (`special` Impregnate host test) and shared AI filters:** fixed upstream in PR #1010 (`06ede8b25`, merged 2026-12-08): `impregnable()` uses `BaseId` with bounds checks (`FUN_005d2140`), `war_cry_reach()` uses `friends()`, and the leash search uses near rooms, non-town and `targetable()`. `F13` stays `UNTESTED` (`UNPROVEN`) while painworm outcomes remain open.
- **Desert turret (skill 0xcb gate, `FUN_005e0980` -> `FUN_005fd470`) and Claw Viper Ex (Charge gate):** fixed upstream in PR #1012 (`5ff63d564`, merged 2026-12-08): the turret per-step rays and target line also require a non-town near room (`0x5fd66b..0x5fd6d8`). Rows stay `UNTESTED` (`UNPROVEN`).

### 2026-12-07

- **F13 Putrid Defiler (`special` search distance):** fixed upstream in PR #996 (`ce498c64e`, merged 2026-12-07) to use `FUN_005dc380` `near_distance` (18/18 oracle cases in `tools/emu/ai_near_search.py`). `F13` stays `UNTESTED` (`UNPROVEN`) while Impregnate state and painworm outcomes remain open.
- **Act 5 AI searches (`F2` Siege Beast, `F19` BaalThrone, `F21` Minion Spawner / Siege Tower):** fixed upstream in PR #1007 (`d82f9ffd5`, merged 2026-12-07) to match `FUN_005dc870` (near-rooms, `near_distance < 0x40`, `friends`), `FUN_005e2b70` (near-rooms, bounds-checked `0x1c5`/`0x1cd`), and `FUN_005e1720` (`friends` + `align == 0`, bounds-checked `0x1ec`; 21/21 oracle cases in `tools/emu/act5_search_filters.py`). `F2`, `F19`, and `F21` stay `UNTESTED` (`UNPROVEN`) while skill effects and wave logic remain open.

## Deviation table, one row per behaviour family

Layer cells: M matches, D deviates, U untested, - does not apply. A trailing `?` marks a cell that is UNPROVEN (untested, or backed only by an inference or an unverified tag).

| id | family | verdict | proof | stats | think | wake | melee_roll | cadence | missiles_flight | status_effects | regeneration | velocity | special | uniques_champions |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| F1 | Reanimated Horde (RotWalker ... Defiled Warrior) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F2 | Siege Beast (Crush Biest) and its Imp riders | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F3 | Snow Yeti (Brute AI) | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |
| F4 | Minion line (Hell Spawn, Slayer, Ice Spawn, Greater Hell Spawn) | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| F5 | Frenzied Ice Spawn (Suicide Minion) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F6 | Succubus line (Vile Temptress, Stygian Harlot, Hell Temptress, Blood Temptress) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | U? | M | M | U? | U? |
| F7 | Succubus Witch line (Vile Witch, Stygian Fury) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | U? | M | M | U? | U? |
| F8 | Overseer line (Shenk the Overseer's class, Lasher, Over Lord, Blood Boss) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F9 | Imp line (Imp1, Imp2, Imp4, Imp5) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| F10 | Frozen Horror | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| F11 | Blood Lord | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F12 | Death Mauler | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F13 | Putrid Defiler | UNTESTED | UNPROVEN | M | U? | M | M | U? | - | M | M | M | U? | U? |
| F14 | Burning Dead Archer (SkeletonBow AI) | MATCH | proven | M | M | M | M | U? | U? | M | M | M | - | U? |
| F15 | Afflicted (Bighead6) | MATCH | proven | M | M | M | M | U? | U? | M | M | M | - | U? |
| F16 | Quill Rat (QuillRat6) | MATCH | proven | M | M | M | M | U? | U? | M | M | M | - | U? |
| F17 | Ancient Barbarians (Talic, Madawc, Korlic; Rocky Summit) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| F18 | Nihlathak | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F19 | Baal (throne Baal, Vile Effigy clone, tentacles, minions, the wave Subjects) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F20 | Act 5 superuniques and champions (Shenk, Eyeback ... Frozenstein, Nihlathak Boss, Baal Subjects) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | M | M | M | U? | U? |
| F21 | Siege engines and spawners (Catapult, Catapult Spotter, Barricade Tower, Minion Spawner, Evil Hut, Act 5 Barbarians, Baal Taunt) | UNTESTED | UNPROVEN | M | U? | M | M | U? | - | M | M | M | U? | U? |

Evidence per cell (tag, count, note) is in the chart file.

## Source sections: deviations, ranked untested layers and work order

The sections below are adapted from our audit notes. Any table row that says U, I, untested or "to build" is UNPROVEN. Each closing step is the work order for that row, in rank order where a rank column exists.

### Answer in ten lines

1. **Class list (D, section 3):** 174 monster ids are named in the `mon` / `nmon` / `umon` columns of the 28 Act 5 levels (Levels.txt Act 4, ids 109 to 136). In Normal only **48 ids in 17 AIs** spawn in the 22 reachable levels (110 to 131); 13 more appear only in the Pandemonium levels 133 to 135, which 1.14d never opens (the cube portals return 0, S monster-ai.md "AncientStatue and the ubers' MonAIs"); 113 are Nightmare / Hell columns only. Plus 24 superunique rows (hcIdx 42 to 65), Nihlathak, the Ancients, Baal and his throne units. They fall into **21 behaviour families** (section 4).
2. **The think matches (V run, section 5):** 34 AIs x 3,000 fresh game.exe cases (seed 20261206) replayed through the head's `rules::mon_think`: 29 AIs 0 differ, including Baal (BaalCrab, his Vile Effigy, tentacles, minions), Nihlathak, Imp, Overseer, Succubus, Blood Lord, Frozen Horror, Death Mauler, Reanimated Horde, Siege Beast, the Minion lines and the Baal wave Subjects. The five with differences are harness artifacts as far as I can tell (D1, D3): the Ancient (468 of 3,000 with the generator's independent distance and spots, 0 act differences once they agree), Putrid Defiler 8, Generic Spawner 7, Catapult Spotter 4, Imp Ride 1.
3. **Stats and cadence rates match (V run):** `boss_level.py` 136,624 cases, 45,348 on Act 5 rows (plain, champion, unique, superunique, minion), 0 differ except one Act 1 Normal champion sub-point case already known; `monstats.py` 2,202 row x difficulty cases equal; `mode_rates.py` 100,000 cases drawn from the Act 5 rows only, 0 differ; `hit_len.py` 110,836 cases 0 differ.
4. **Monster missile records match (V run):** 29,471 cases over 30 Act 5 shooter rows (Imp 1, 2, 4, 5, Burning Dead Archer, Afflicted, Quill Rat among them), physical 0 differ, 8,530 element and poison comparisons 0 differ. Not compared: Madawc's thrown axe (D4) and flight (L6).
5. **Baal's action choice matches (V run):** four of the five upstream oracles (melee 2,048, blocked line 1,536, clear line 1,536, dispatch 1,536 cases) FAIL as shipped at this head and all five (hand predicate 3,840 cases too) pass with one input added (D2: Baal's teleport asks `room_spot` since commit <build>, the oracles predate it). That is a diagnosed harness drift, not a d2d deviation. Clone count 24, portal range 11, target score 10, Korlic 1,024, Madawc 1,152, imp teleport 1,088, imp ride 1,024, catapult 5, spawner 9 and three minion-list oracles: 0 differ.
6. **Verdicts (21 families): 5 MATCH, 0 DEVIATES, 16 UNTESTED.** MATCH needs stats, think and cadence rates V run and no skill effect left uncompared (the Snow Yeti, the Minion lines and the three reused Act 1 shooters). Every other family has a skill, a summon or a quest rule whose EFFECT was never run against game.exe (section 6).
7. **No new d2d deviation is proven.** The Act 1 deviations Arach (883 of 3,000), Fetish (16 of 3,000) and the Foul Crow Nest label persist at the new head (V run, section 5), unchanged in kind. **No PR candidate** (section 9).
8. **The risk is in the layers nobody compared** (section 6): Baal's skill effects and the throne's wave logic (`BaalThrone`, no generator), monster skill effects (Blood Lord Frenzy, Imp bolt / fireball, Death Maul, Impregnate, Arctic Blast, Overseer Whip, the Succubus curses), the attack cadence loop and hit recovery, missile flight, pack integration.
9. **Act 2:** it HAS chart data (four part files and the combined `fidelity-chart-act1-2.json`, 85 families) and matrix rows; nothing was missing, nothing built here (section 12).
10. **Bot findings B1 to B4** (section 8, not changed). **Glossary:** no missing term.

### Deviation list for d2d vs game.exe (Act 5)

| id | game.exe | d2d head | tag | differential |
|---|---|---|---|---|
| D1 | Ancient think (dispatch `0x5ef1a0`: Talic, Madawc FUN_005eeda0, Korlic FUN_005ef010) reads the AI-distance parameter (FUN_006416d0, hooked to the case's `dist`) | `ancient` (`thinks/act5.hpp:367-405`) recomputes it from the unit spots and sizes (`point_apart`); the real feed (`game/ai/act5.cpp:90-98`) passes the same two quantities | V run 468 of 3,000 differ with independent scene draws, 0 act differences with `tie`; equal in play is I (both are the unit-to-target distance less sizes) | yes: `our emulator driver`; a clean fix is in the generator (tie spots to dist for Ancient), not in d2d. **Not a d2d deviation** |
| D2 | Baal chooses Teleport in the melee, blocked and clear cases the oracles cover | `baal_crab` (`thinks/act4.hpp:307-390`) teleports only when `input.room_spot` finds a room spot (commit <build>, 2026-11-20); the oracles (`tools/emu/ai_baal_*.py`) predate it and give none, so d2d idled | V run: 4 of 5 oracles fail as shipped (case 10, 51, 49), all five pass (2,048 / 1,536 / 1,536 / 1,536 / 3,840) with `room_spot` set | yes: `our emulator driver` (applies the one-line input). Upstream oracle fix, not a d2d fix |
| D3 | Putrid Defiler, Generic Spawner, Catapult Spotter, Imp Ride: the cast skill number / spot in cases where the generated scene leaves a skill slot unset | the row's own skill id | V run 20 of 12,000 (0.17 percent); I that the cause is the scene (the MonStats rows always set the slots) | yes: same replay; to close, give the scene real slots |
| D4 | Madawc's MissA1 `ancient throwing axe` | the oracle's case line breaks on the spaces in the name | V run: 529 of 30,000 cases dropped | yes: quote the name in `mm_diff.py` |
| D5 | monster skill effects (L15) | `fight/`, `ai.cpp` | U | to build: per skill run the do-function (`FUN_005d1800` Cry Help, `FUN_005d1f70` Whip, `FUN_005d2250` Impregnate, `FUN_005d2320` Stomp, the curses, Frenzy, Arctic Blast, Death Maul damage, Baal's skills, Nihlathak's) on a fixture unit and compare the stats / states / missiles it leaves, as `mf2c` plans for Act 2 |
| D6 | `BaalThrone` (MonAI 134, FUN_005ef320: waves, flags, next frame, superunique 61..65 via FUN_005ef210, the leave after five `baalcrabstairs`), `BaalToStairs` (138, FUN_005ef620) | `game/ai/act5.cpp:239-336` (not a `rules::mon_think` row: `thinks.cpp:56` lists both as game side) | V read both; no generator | to build: add `BaalThrone` to `mon_ais.py`'s AIS with a scene of players and monsters within 64, or run `FUN_005ef320` for the wave counter and timing |
| D7 | L6 flight, L7 loop, L9 path, L12 pack integration | as Act 1 | U | the Act 1 plans (act1 doc section 6) apply unchanged |
| D8 | the upstream oracle scripts include `rules/thinks/*.hpp` and `rules/monsters.hpp`, paths that moved in the 2026-11-23 reorganisation | | tooling drift (V run: compile failed) | `our emulator driver` adds an include shim; upstream scripts need the new paths |
| D9 | Act 1 deviations at the new head (refresh, not Act 5): Arach 883 and Fetish 16 of 3,000, Foul Crow Nest label | as the Act 1 audit D1, D2 | V run | unchanged; the Act 1 candidate branch a fork branch is not part of this head |

### Ranked open layers (by expected effect on Act 5 Normal kills and gates; I for the size)

| rank | item | why | closing step |
|---|---|---|---|
| 1 | **D6 Baal's throne**: `BaalThrone` waves, the five wave kinds, Baal's skill effects (Nova, Inferno, Tentacle, Cold Missiles, Teleport, Clone) | Baal is the act boss, the gate of the "solid build" definition and the longest fight; only his choice is compared | add `BaalThrone` and the Baal skills to `mon_ais.py` / a skill-effect oracle (D5) |
| 2 | **L15 skill effects of the common families** (Imp 22.7 percent of the placed units, Minion line 19.5, Reanimated Horde 14.9, Death Mauler 11.7, Succubus and Witch 6.9, Blood Lord 4.8) | they are most of the random damage and the curses change the hero | D5 plan: do-function runs on a fixture, compare states and missiles |
| 3 | **L7 loop and L10 gate** (all families) | one frame of a short swing is 4 to 8 percent | the Act 1 item 2 plan |
| 4 | **Succubus / Witch curses** (Defense Curse, Blood Mana, Amplify Damage, Weaken) | d2d's curse put rule differs for monsters); how a monster's curse lands on the hero is untested | an oracle for the curse put on a player (state, length, stat) |
| 5 | **L6 flight** (Imp bolts, Arctic Blast, archers) | shooters and casters are about a fifth of the random spawns | the Act 1 item 3 plan |
| 6 | **Ancients arena rules** (a5q5: altar, wake, statues, portal count) and Nihlathak | one-off fights, quest gates, read upstream only | quest oracles (`quest_rite_object.py` exists, ten cases) |
| 7 | **L12** Cry Help radius, minion lists, rally | Overseer packs, Hell Spawn groups | the Act 1 item 4 plan |

