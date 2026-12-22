# Act 1 (Normal): monster fidelity, game.exe 1.14d against d2d

> Status: UNPROVEN leads plus some proven rows, dated 2026-12-06. Rows tagged UNPROVEN are not claims. Read the [README](README.md) for the tags. Nothing here is posted to upstream.

## State

Families audited: 23. Verdicts: DEVIATES 0, MATCH 18, UNTESTED 5 (updated 2026-12-22, see Updates). Families whose verdict is UNTESTED are UNPROVEN as a whole. Machine-readable chart: [data/act1-fidelity-chart.json](data/act1-fidelity-chart.json).

## Updates

### 2026-12-22

- **Shared deaths/boss hooks liveness order, `mon_bin` `BaseId`, and type bounds (`components/game/fight/deaths.cpp`, `FUN_005a3aa0` / `FUN_005541b0` / `FUN_005a3e70` / `FUN_005a2cc0` / `FUN_005b21b0` / `FUN_0063e940`, affecting all acts including Andariel `killself` and `is_demon`):** fixed upstream in PR #1215 (`d8776f270`, merged 2026-12-22): checks `mode_live()` before `uninterruptable()`, translates `family_mods` `BaseId` via `mon_bin`, empty-`mon_bin` fallback in `quest_death()`, and bounds-checks `monster.type` across `suicide_blast`, `kill_events`, `killed` (`loot.drop`), and `pet_strike` (`36` oracle cases in `tools/emu/deaths_boss_hooks.py`).
- **Summons corpse/liveness/`mon_bin` batch (`components/game/fight/summons.cpp`, `FUN_00645510` / `FUN_004638a0` / `FUN_005541b0` / `FUN_005c4430` / `FUN_006235a0` / `FUN_0056d2c0`, affecting all acts):** fixed upstream in PR #1211 (`e8d9551c4`, merged 2026-12-22): bounds-checked `corpse.type` in `corpse_takes()`, `usable_corpse()` in `corpse_near()`, bounds-checked `type`/`mon_npc` and `mon_bin` `0x16b`/`0x16c`/`0x1a1`/`0x1a2` resolution with empty-`mon_bin` fallback in `summon_one()`, and `pet.target_hero < 0` + bounds-check + mode-only liveness in `pet_breath()` (`40` oracle cases in `tools/emu/summons_corpse_bin.py`).
- **Shadow Master near-room scan / worth-chasing batch (`components/game/fight/pets.cpp`, `FUN_005eb6d0` / `FUN_005eb650`, affecting all acts):** fixed upstream in PR #1201 (`a9ac830a5`, merged 2026-12-22): mode-only liveness (`!gone && mode != "DT" && mode != "DD"`), attackable flag `0x04`, alignment (`!friends(2, align)` / `friends(2, align)`), `mon_bin` trap ID resolution (`0x19a..0x1a0` excl. `0x19e`), and bounds-checked `type`/`mon_is_npc`/`pet.target` (`40` oracle cases in `tools/emu/shadow_master_scan.py`).

### 2026-12-21

- **Shared second-target / pet search (`components/game/ai/search.cpp`, `components/game/fight/pets.cpp`, affecting all acts):** fixed upstream in PR #1192 (`3258fda6e`, merged 2026-12-21): `rules::room_order` (`room_stamp` desc, including mixed monster + hostile player interleaving in `pet_second_foe`), mode-only liveness + attackable flag `0x04`, searcher liveness gating in `pet_second_foe`/`pet_nears`, and bounds-checked `other.type` (`32` oracle cases in `tools/emu/second_target_search.py`).
- **Shared `Monster` helpers (`components/game/ai/units.hpp`, affecting all acts):** fixed upstream in PR #1191 (`8e24d2a01`, merged 2026-12-21): `Monster::usable_corpse()` (`!gone && mode == "DD" && !corpse_used && !shatter`), bounds-safe `block_chance()`, `target()`, and `crush_divisor()`, and direct `#include <npc.hpp>` in `tests/game/test_countess_mist.cpp` (`20` oracle cases in `tools/emu/monster_units_helpers.py`).

### 2026-12-20

- **A1-F2 Fallen Shaman (`FUN_005f1380` unique & `FUN_005dcda0` group corpse search):** fixed upstream in PR #1117 (`1b78f04d6`, merged 2026-12-16) for `align == 0`, `DD` mode-only, `!gone`, self-exclusion, and bounds-checked `mon_bin` `0x13`/`0x3a` + `other.type` lookups (`180` oracle cases in `tools/emu/act1_search.py`). `A1-F2` stays `UNTESTED` (`UNPROVEN`).

### 2026-12-13

- **A1-F6 Crows and nests (`special` nest clearance):** fixed upstream in PR #1075 (`841480c36`, merged 2026-12-13) for `nest_spot_free` (`FUN_005fd350`) `0x3c01` / `0x1c0` collision masks and bounds-checked `mon_bin` `BaseId` lookups. `A1-F6` stays `MATCH` (`proven`).
- **A1-F2 Fallen Shaman (`special` D4 / Rank 5):** fixed upstream in PR #1077 (`b4598267b`, merged 2026-12-13): `corpse_place()` passes `0x3c01` collision mask to live `Crowd` checks (`FUN_005fd470`) and `Resurrect` sets `seq_once = true` (`0x40`) with a live `0x3c01` cast-time re-check (`FUN_005ccb10`; `494` oracle cases in `tools/emu/resurrect_place.py`). `A1-F2` stays `UNTESTED` (`UNPROVEN`) while raise outcome remains open.

### 2026-12-07

- **A1-F2 Fallen Shaman (`special` corpse search):** fixed upstream in PR #996 (`ce498c64e`, merged 2026-12-07) to use `FUN_005dc380` `near_distance` (accounting for corpse `SizeX`) verified by 18/18 `Game.exe` oracle cases (`tools/emu/ai_near_search.py`). `A1-F2` stays `UNTESTED` (`UNPROVEN`) while raise outcome and line-of-sight tests remain open.
- **Shared combat / area filters (PR #995):** fixed upstream (`64df26649`, merged 2026-12-07) to match `FUN_0056bad0` / `FUN_0056b7e0` ally exclusion and integer-subtile `area_reach` across `area_damage`, Fury, Strafe, Static Field, Corpse Explosion, and `in_aura` (verified by 18/18 oracle cases).

### 2026-12-06

- **A1-F6 Crows and nests: MATCH (V run).** Fixed upstream in PR #986 (`ff94232f0`): `FoulCrowNest` (`FUN_005f6650`) ends with `FUN_005ddfc0(0, 0, 0)` (gone) rather than `die`. Fresh `Game.exe` replay (`mon_ais_pace.py`, seed `20261206`): `0 of 3,000` differ.
- **A1-F16 Fetish: MATCH (V run).** Upstream commit `70a2d11a6` fixed the target life input feed (`FUN_00621f20`). Fresh `Game.exe` replay (`mon_ais_act1.py`, seed `20261206`): `0 of 3,000` differ (think and pace back-off rule).

- **A1-F17 Arach: MATCH (V run).** 0 of 3,000 think cases differ (seed 20261204) after upstream PR #972, merged 2026-12-06.
  - **The charge is a walk.** `FUN_005ded40` calls `FUN_005deb60` with mode 2 (WL) after path type 13 (`FUN_005a6260`), as `FUN_005dec80` does; only `FUN_005defb0` and `FUN_005ded20` pass 0xf (RN). The earlier "charge is a run" (D2) was the oracle's label: `mon_ais.py` hooked `FUN_005ded40` as `run`. The outside sources that said "walk with path type 13" were right. The same mislabel had five other thinks running where game.exe walks; #972 fixes those too (issue #969).
  - **Spider Lay** is cast at no unit (`FUN_005dead0` unit 0, 0x5f46f8..0x5f4712).
  - **The leftover 101** were the oracle's flags-0 back-off rule, which named only Terror and Vampire. d2d's "think aidel on" was right.
- **D7 / item 4, L12 pack integration:**
  - **Near lists: V run.** Equal on Act 1 levels 2..18, map seeds 1, 20261205 and 777: 0 differences in 2,681 room lines (`near_rooms.py` against `test_room_near --near`).
  - **The Fallen's dying scan: fixed upstream (PR #978, issue #974).** It reads each near room's ring of its last four deaths (`FUN_005f02c0`, `FUN_0061afa0`, `FUN_005a6ff0`), not the whole pack. V read, with tests.
  - **The shaman's corpse search and the rally:** go through `near_order` (V read).
- **A1-F15 Skeleton Mage, A1-F18 Vampire, and Corrupt Archer, Bighead, Arach: think V run.** 0 of 15,000 cases differ (3,000 each, `mon_ais_act1.py` seed 20261205) against upstream main plus PR #972.
- **A1-F21 The Countess:** her fire wall's point is taken as it fires: the target unit's spot then, else her path's point (`FUN_005c9ea0`). Fixed upstream in PR #978 (issue #975; V read, `test_firewall_point`).
- **A1-F2 Fallen Shaman, D4:** the raise (`FUN_005cc960`) reads the same as d2d's Resurrect. V read; the line test with real collision was not run.
- **D8 unique effects:** Lightning Enchanted's sparks (`FUN_005a29a0`) read the same in full: the 10-frame gate, level mlvl / 2, 8 lightunique N / E / S / W x 2. V read. Fire Enchanted's blast has an upstream oracle (`death_blast_thorns.py`).
- **Item 2, L6 monster missile flight:** `missiles.py` with the Act 1 shooters' rows added (bighead, spike, cr_arrow, shafire, skmage, vampirefireball) gives 1 mismatch in 23,000 flights. The one case is unexplained (U): cr_arrow4 passes a size-3 foe beside the shooter in game.exe, but the copy hits it.
- **D4 Andariel spray (SQ):** at rate 256 game.exe files the SQ end at +18 (V run, `FUN_005539b0` driven by an emulator script), the same as d2d. The "19 against 18" isn't the mode's length.

## Deviation table, one row per behaviour family

Layer cells: M matches, D deviates, U untested, - does not apply. A trailing `?` marks a cell that is UNPROVEN (untested, or backed only by an inference or an unverified tag).

| id | family | verdict | proof | stats | think | wake | melee_roll | cadence | missiles_flight | status_effects | regeneration | velocity | special | uniques_champions |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| A1-F1 | Fallen | MATCH | proven | M | M | M | M | U? | - | M | M | M | U? | U? |
| A1-F2 | Fallen Shaman | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A1-F3 | Zombie | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| A1-F4 | Skeleton | MATCH | proven | M | M | M | M | U? | - | M | M | M | U? | U? |
| A1-F5 | Corrupt Rogue | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| A1-F6 | Crows and nests | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| A1-F7 | Corrupt Archer | MATCH | proven | M | M | M | M | U? | U? | M | M | M | M | U? |
| A1-F8 | Quill Rat | MATCH | proven | M | M | M | M | U? | U? | M | M | M | M | U? |
| A1-F9 | Corrupt Lancer | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| A1-F10 | Brute | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| A1-F11 | Skeleton Archer | MATCH | proven | M | M | M | M | U? | U? | M | M | M | M | U? |
| A1-F12 | Bighead | MATCH | proven | M | M | M | M | U? | U? | M | M | M | M | U? |
| A1-F13 | Goatman | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |
| A1-F14 | Wraith | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| A1-F15 | Skeleton Mage | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A1-F16 | Fetish | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| A1-F17 | Arach | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |
| A1-F18 | Vampire | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A1-F19 | Gargoyle Trap | MATCH | proven | M | M | M | - | U? | U? | M | M | - | - | U? |
| A1-F20 | Act 1 uniques and champions | UNTESTED | UNPROVEN | M | - | M | M | U? | U? | M | M | M | U? | U? |
| A1-F21 | The Countess | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A1-F22 | Blood Raven | MATCH | proven | M | M | M | M | U? | U? | M | M | M | U? | U? |
| A1-F23 | Griswold, Smith, Andariel | MATCH | proven | M | M | M | M | D | U? | M | M | M | M | U? |

Evidence per cell (tag, count, note) is in the chart file.

## Source sections: deviations, ranked untested layers and work order

The sections below are adapted from our audit notes. Any table row that says U, I, untested or "to build" is UNPROVEN. Each closing step is the work order for that row, in rank order where a rank column exists.

### Answer in nine lines

1. **Class list (D):** 57 monster ids are named in the Act 1 `mon` / `nmon` / `umon` columns of Levels.txt (40 Act 1 levels); 55 of them spawn in Normal (`foulcrow1` Foul Crow and `foulcrow2` Blood Hawk are NM / Hell columns only: in Normal the crows come out of the Foul Crow Nest and Blood Hawk Nest rows), plus the Act 1 superuniques (Bishibosh, Bonebreak, Coldcrow, Rakanishu, Treehead WoodFist, Griswold, The Countess, Pitspawn Fouldog, Flamespike, Boneash; Corpsefire is a zombie1 superunique) and the act bosses Blood Raven, The Smith and Andariel. They fall into 23 behaviour families (section 4).
2. **The rule layers match.** Base stats of every row: 242,220 cases and 85,213 real Normal units, 0 differ (V run, S monster-stats-trace). Wake radius and think cadence: 141,088 and 55,268 cases, 0 differ (V run, S mon-wake-trace). Melee roll, to-hit and get-hit: 100,000 / 100,000 / 100,672 cases, 0 differ (V run, S monster-attack-trace). Velocity: 122,646 cases x 2 seeds, 0 mismatches (V run, S fid-monster-move). The think of 20 Act 1 AIs was run in game.exe against d2d (V run, S monster-ai-trace, monsterai2-trace, covmonai2-trace, monsterskill-trace).
3. **Most deviations those traces found are already fixed in the compared d2d build (V read, section 2):** the 75 percent base velocity (#171, 2026-11-02), the paces of Zombie, Brute, Blood Hawk, Corrupt Rogue and Lancer, Fetish, the Fallen flee, the shaman corpse reach (#167, 2026-11-02), boss and minion level / experience / mods (#157 and later), monster regeneration (hostile monsters too, `fight/strike.cpp:1031`), missile physical brackets, HitShift, row element and the can-block gate (2026-11-01 and 2026-11-15), Nightmare / Hell area level (`start_level`), ghostly speed. `rule-coverage.md`.
4. **Verdicts (23 families, after the night run, section 14): 15 MATCH, 3 DEVIATES (Foul Crow Nest label, Fetish back-off, Arach charge), 5 UNTESTED** (section 4 rows are the pre-run text; section 14 lists the changes). MATCH means: stats V run, think V run, and the head has the rule by V read; the "after the fix" replay of the committed corpora is in the head's CI (S), not re-run here.
5. **Open deviation (D, small):** Foul Crow Nest ends with mode 0 + flag 0x20000, d2d with `die` (521 of 1,500 act labels, effect I).
6. **The risk that remains is in the layers nobody compared, not in the rules:** monster attack and cast cadence in frames, monster missile flight and collision, path and crowd behaviour at doors, pack integration (room scan reach, rally, dying scan), Fallen Shaman Resurrect outcome, and the runtime effects of unique mods. All are U; section 6 ranks them (top 10 with closing steps).
7. **Which monsters could make Normal Act 1 easier or harder than the original (I, section 7):** the Fallen family is 41.5 percent of all kills in the recent lab logs and its think is exact; the families that could move the numbers are the shooters (about 15 percent of kills: flight U, direction unknown, a quarter-turn aim comment in d2d points to EASIER), the shamans (7.7 percent: raise outcome U) and every melee family through the cadence layer (U, either way). A guess at the size is a factor between 0.9 and 1.15 on hero damage taken (I, labelled in section 7).
8. **No PR candidate** (section 9): nothing here is a proven d2d deviation, because no differential was run.
9. **Bot findings B1..B5** (described, not changed, section 8). **Glossary:** no missing term.

### Deviations (open at head) and the top 10 ranked

Deviation list for d2d vs game.exe at the head (rule on both sides; tag; differential):

| id | game.exe | d2d head | tag | differential |
|---|---|---|---|---|
| D1 | Foul Crow Nest ends with `FUN_005ddfc0(0,0,0)` (mode 0, flag 0x20000) | `die` | V run 521 of 1,500 labels; effect I | yes: `our emulator driver` (built, monsterai2) |
| D2 | Arach: charge is a run (`FUN_005ded40`); Spider Lay casts at no unit | walk + state 2 (`thinks/act1.hpp:312-337`) | V run before (337 / 41 of 1,500); head V read | yes: `covmonai2` Arach cases against the head |
| D3 | Blood Raven: pace 100 on walks, target-home test, boundary `> 50` | new port (C8) | V run before (985 of 1,500); after U | yes: `our emulator driver` against the head |
| D4 | shaman Resurrect usable only with corpse target and clear line (`FUN_005fd470`, `0x5fd4b9..0x5fd4f5`) | `input.usable` fed where a think asks (`ai.cpp:1400`) | V read both; effect U | yes, to build: replace the collision scene with a real one |
| D5 | **L6** monster missile flight, speed, collision, aim | engine in `ai.hpp` / `fight/` | U | to build (item 2 below) |
| D6 | **L7** attack and cast frames | `npc_timing` | U | to build (item 1 below) |
| D7 | **L12** room list reach for dying / rally / corpse / active rooms | cell radius | U | to build (item 4) |
| D8 | unique runtime effects: Fire Enchanted death explosion, Lightning Enchanted spark, Spectral Hit, Teleport, Multishot | mod bits and handlers in head (read, not run) | U | to build (item 9) |
| D9 | Corrupt Lancer `params[8] + 0xe`, archers' second target `FUN_005ddc30` set equal to the primary in both harnesses | feeds `input.second` | U | extend the scene (item 7) |
| D10 | Blood Raven's arrow damage from her weapon (monster-missile D5) | A1 stat x 128 / 128 | V run spread, formula U | none yet |

Ranked by effect on Act 1 kill rate, hero danger and the gate numbers (share of kills from section 3; I for the effect size). Each has a proposed closing step; none has a fix branch (no differential run).

| rank | item | why | closing step |
|---|---|---|---|
| 1 | Re-run the old Act 1 think differentials against the head (Zombie, Brute, Blood Hawk, Corrupt Rogue / Lancer, Fetish, Fallen flee and command, Arach, Blood Raven, Foul Crow Nest, Wraith, Skeleton Archer) and write the after counts | turns about 40 percent of kills worth of stale "DEVIATES" rows (ledger) into V run 0; cheap | emulator, existing harness: `our emulator driver` and `our emulator driver` (ours) plus `mon_ais_pace.py` (in the head's tree) with 3,000 cases each, fresh seeds, d2d side = the head's `rules::mon_think`; oracle = act, pace, effects, seed after |
| 2 | **L7 cadence**: action frame and mode length of A1 / A2 / SC / S1 / SQ / GH per Act 1 class (damage rate is cadence x damage; the riskmap's attack-rate-as-IAS flag) | every melee family and every shooter; Fallen alone is 41.5 percent of kills; a one-frame error in a 12-frame swing is 8 percent | emulator: new `our emulator driver`: run `FUN_005a7c20` (mode start) and `0062a710` (frames) for each class and mode with AnimData, record action frame, length and next think frame; oracle = d2d `npc_timing(...)` and `anim_rate_pct` at the same inputs |
| 3 | **L6 monster missile flight** (arrows cr_arrow1-4, skbowarrow1-3, spike1-4, bighead1-4, skmage3-4, shamanfire, vampire missiles) | about 15 percent of kills are shooters; the aim comment in d2d (`ai.cpp:2202`, "aimed off by up to a quarter turn") suggests d2d misses more (EASIER) | emulator: launch from fixed positions and directions in a real room (the mm_launch Blood Moor bring-up), run the move and collide functions (`FUN_0064a930` family) frame by frame, compare position per frame and hit frame with d2d's missile step |
| 4 | **L12 pack integration**: room scan reach for the Fallen dying scan, rally and shaman corpse search; active-room rule; first think | the Fallen packs are 41.5 percent of kills, the rally / flee changes how a pack arrives | emulator: `FUN_00619790` near-room list vs d2d `near_order` / cell radius on populated rooms (extend `mon-wake` harness: replace the hook that returns "none"); oracle = the set of units found |
| 5 | **F2 raise outcome**: life, mode, delay and group links of a Resurrected Fallen; `FUN_005fd470` line test with real collision | shamans are 7.7 percent of kills and re-raising adds kills per clear: direction ambiguous | emulator: run `FUN_005ccb10` / `FUN_005cc960` on a populated corpse, read stats and flags; D4 line test through the collision scene |
| 6 | **L9 path and crowd at doors and corners** | kill rate is bounded by getting to the monster open | emulator: path result and step count for fixed start / target pairs on Blood Moor and Cave 1 (`walk_speed.py` family, `FUN_005dec80`); oracle d2d path |
| 7 | **L10 monster hit recovery** (GH gate and length when the hero hits) | decides how often a Sorceress's bolts flinch a pack: kill time on every family | emulator: `FUN_0057cb00` with a monster defender across life and hit class, then the GH mode length; oracle = d2d `get_hit` and the GH timing |
| 8 | **F15, F18** SkeletonMage and Vampire (think, missile records, generic SC casts) | few kills, but Vampire fireball / meteor is the largest hit in Catacombs 3 | existing harness extended: `mon_ais_act1.py` for SkeletonMage and Vampire, 3,000 cases each, plus `mon_missile.py` rows skmage3/4 and the four Vampire skills |
| 9 | **F20 unique runtime effects** (Fire Enchanted explosion, Lightning Enchanted spark per hit, Spectral Hit, Teleport, Multishot volley) | Normal Act 1 uniques (Bishibosh 0.1 %, Treehead, Rakanishu) are rare kills but the dangerous ones | emulator: run the handlers `FUN_005a1080` family at hit / death on one unique per mod; oracle = missiles and damage records in d2d |
| 10 | **F21, F22 Countess firewall and Blood Raven arrow damage** | gate-adjacent bosses (Countess for the clvl 18 Sorceress route, Blood Raven for the Rogue) | emulator: `CountessFirewall` cast records and Blood Raven weapon damage per launch (monster-missile D5); oracle = head `countess_firewall`, her arrow record |

