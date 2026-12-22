# Act 2 (Normal): monster fidelity, game.exe 1.14d against d2d

> Status: UNPROVEN leads plus some proven rows, dated 2026-12-06. Rows tagged UNPROVEN are not claims. Read the [README](README.md) for the tags. Nothing here is posted to upstream.

## State

Families audited: 62. Verdicts: DEVIATES 0, MATCH 23, UNTESTED 39 (updated 2026-12-22, see Updates). Families whose verdict is UNTESTED are UNPROVEN as a whole. Machine-readable chart: [data/act2-fidelity-chart.json](data/act2-fidelity-chart.json).

## Updates

### 2026-12-22

- **Shared AI Charge swing (`A2` vs `A1`) and `in_melee` `BaseId` resolution (`components/game/ai.cpp`, `FUN_005cf6b0` / `FUN_00622c40` / `FUN_00463860` / `FUN_00463900`, affecting `A2A-D6`/`A2B-F13`/`A2D-A2D3` Claw Viper / Fangskin Charge `A2` and `A2D-A2D11` Duriel):** fixed upstream in PR #1213 (`5b4cdae8a`, merged 2026-12-22): resolves `BaseId` `0x49`/`0xd3` via `mon_bin` with empty-`mon_bin` fallback (`19` oracle cases in `tools/emu/ai_charge_melee_baseid.py`).
- **Shared player melee reach / target moving bonus (`components/game/fight/tick.cpp`, `FUN_00622c40` / `FUN_00622dc0` / `FUN_00463860` / `FUN_00463900`, affecting `A2A-D3` Black Raptor / Vulture and Act 3 `F9`/`F15`):** fixed upstream in PR #1212 (`b64a3a215`, merged 2026-12-22): bounds-checked `monster.type` / `actor->attack_mon` and `mon_bin` `0x102`/`0x105`/`0x6e` `BaseId` resolution, `WL`/`RN` moving reach, and `d2d::rules::melee_reach` in `in_reach()` (`36` oracle cases in `tools/emu/player_melee_reach.py`).
- **Shared mercenary melee reach (`FUN_00622c40` / `FUN_005e5050`, `components/game/fight/merc.cpp`, affecting all acts):** fixed upstream in PR #1204 (`ecf1e0acb`, merged 2026-12-22): wired `d2d::rules::melee_reach(...)` with `0x804` sight check (bypassed at `apart <= 0`) and `< MeleeRng + 8` tentacle/watcher bonus (`BaseId` `0x102` / `0x105` via `mon_bin`), bounds-checked `actor->merc_target` / `merc->type` / `target.type`, and used mode-only liveness (`!gone && !DT && !DD`) on SQ hits, melee blows, and chase stops (`25` oracle cases in `tools/emu/merc_melee_reach.py`).

### 2026-12-21

- **`A2A-D3` Vulture (`Act2Ai::vulture`, `FUN_005f30f0` -> `FUN_0063ea40`):** fixed upstream in PR #1190 (`632b5c321`, merged 2026-12-21) for mode-only `!gone && mode != "DT" && mode != "DD"` liveness (`20` oracle cases in `tools/emu/ai_liveness_misc.py`). `A2A-D3` stays `MATCH` (`proven`).

### 2026-12-20

- **Act 2 AI searches (`A2B-F4` Sand Raider `FUN_005f06b0`, `A2B-F6` Panther `FUN_005b0d00`, `A2B-F12` / `A2D-A2D1` Greater Mummy & Radament `FUN_005f2a00`):** fixed upstream in PR #1112 (`83a071d96`, merged 2026-12-16) for `FUN_0063ea40` `DT`/`DD` mode-only liveness (`!gone`), `FUN_00625480`/`FUN_00625d10` 256ths fine-life inequality (`aid`), `DD` mode corpse check, and bounds-checked `mon_bin[0xe5]` / `other.type` (`183` oracle cases in `tools/emu/act2_search.py`). `A2B-F6` stays `MATCH` (`proven`); `A2B-F4`, `A2B-F12`, and `A2D-A2D1` stay `UNTESTED` (`UNPROVEN`).
- **Shared monster knockback & `A2A-D7` Sand Leaper (`LAB_005a77d0` / `Fight::knock_back` & `Fight::struck_event`):** fixed upstream in PR #1118 (`5b1dd2603`, merged 2026-12-16) for `mode == DT` skip (`0x5a7814`), bounds-checked `target.type` (`FUN_0046c140`), `mon_bin[0x4e]` `BaseId` lookup (`FUN_00463860`), and `level == nullptr` guard (`160` oracle cases in `tools/emu/monster_knockback.py`). `A2A-D7` stays `UNTESTED` (`UNPROVEN`).

### 2026-12-13

- **A2A-D5 / A2B-F8 Sand Maggot (`MagottDown`) and A2B-F12 / A2D-A2D1 Greater Mummy / Radament (`Bestow`, D11):** fixed upstream in PR #1079 (`fe70fb534`, merged 2026-12-13) to compute `FUN_00483360` `mul_div` against current (`FUN_005cb300`) and max (`FUN_005cc840`) fine life in `256`ths capped at `max_life_fine()`, and check `skill_unit` before `seq_once` (`0x40`) or `caster.seed` (`235` oracle cases in `tools/emu/monster_heals.py`). Rows stay `UNTESTED` (`UNPROVEN`) while remaining maggot/raise outcomes stay open.
- **A2B-F12 / A2D-A2D1 Greater Mummy / Radament (`special` D4 / D5 / D11):** fixed upstream in PR #1077 (`b4598267b`, merged 2026-12-13) to pass `0x3c01` into live `corpse_place()` `Crowd` checks (`FUN_005fd470`) and enforce `seq_once = true` + live cast-time `0x3c01` clearance in `Resurrect2` (`FUN_005ccb10`; `494` oracle cases in `tools/emu/resurrect_place.py`). Rows stay `UNTESTED` (`UNPROVEN`) while remaining raise/skill outcomes stay open.

### 2026-12-08

- **A2A-D3 Black Vulture Nest / Vultures (`special` search):** fixed upstream in PR #1011 (`bbd74710d`, merged 2026-12-08): Vulture weak-life target uses the 256ths threshold with near-room reach (`FUN_005f30f0`, 14/14 oracle cases in `tools/emu/vulture_vilemother_search.py`). `A2A-D3` stays `MATCH` (`proven`).
- **A2A-D6 / A2B-F13 Claw Viper (`special` Charge gate) and A2A-D7 Sand Leaper (`special` Leap gate):** fixed upstream in PR #1012 (`5ff63d564`, merged 2026-12-08) to match `FUN_005fd470` (`0x5fd470..0x5fd7a9`; 227/227 oracle cases in `tools/emu/skill_usable.py`): Charge needs a non-town near room and a clear 0xc01 line; Leap checks the exact unshifted landing `2*target - self` (0x3c01 spot, 0xc01 line, non-town near room) instead of a shifted free spot. These rows stay `UNTESTED` (`UNPROVEN`) while the skill effects and flight remain open.

### 2026-12-07

- **A2B-F9 Black Locusts (`melee_element`) and A2C-C7 Wraith (`special`): MATCH (V run).** Upstream commits `9baf321c1`..`ac114c90f` ported monster `El` life, mana, and stamina drains (`FUN_005a4f50`, `FUN_0057a8e0`, `FUN_0057aa60`; verified by 4,000 cases in `tools/emu/monster_drain.py`). `A2B-F9` and `A2C-C7` move from `DEVIATES` to `MATCH` (`proven`).
- **Act 2 AI searches (`A2B-F4`, `A2B-F6`, `A2B-F12`, `A2D-A2D1`):** fixed upstream in PR #997 (`a561fbcd4`, merged 2026-12-07) for Panther `BaseId` (`FUN_005b0d00`), Sand Raider `align == 0` (`FUN_005f06b0`), and Greater Mummy / Radament `friends` + `align != 2` + `udead` before `in_reach` + champion skip (`FUN_005f2a00`), verified by 16/16 `Game.exe` oracle cases (`tools/emu/act2_search.py`). Overall verdicts stay unchanged (`A2B-F6` `MATCH`; `A2B-F4`, `A2B-F12`, `A2D-A2D1` `UNTESTED` while Fire Hit / Resurrect / Bestow outcomes remain open).

### 2026-12-06

- **A2A-D3 Black Vulture Nest and Black Raptor: MATCH (V run).** Fixed upstream in PR #986 (`ff94232f0`): `FoulCrowNest` (`FUN_005f6650`) ends with `FUN_005ddfc0(0, 0, 0)` (gone). Fresh `Game.exe` replay (`mon_ais_pace.py`, seed `20261206`): `0 of 3,000` differ.

## Deviation table, one row per behaviour family

Layer cells: M matches, D deviates, U untested, - does not apply. A trailing `?` marks a cell that is UNPROVEN (untested, or backed only by an inference or an unverified tag).

| id | family | verdict | proof | stats | think | wake | melee_roll | cadence | missiles_flight | status_effects | regeneration | velocity | special | uniques_champions | melee_element | cadence_loop | missile_record |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| A2A-D1 | Plague Bearer, Lost City, Dark Elder row | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | U? | M | M | - | U? |  |  |  |
| A2A-D2 | Crusher (Canyon of the Magi) | MATCH | proven | M | M | M | M | U? | - | U? | M | M | - | U? |  |  |  |
| A2A-D3 | Black Vulture Nest and Black Raptor (Far Oasis) | MATCH | proven | M | M | M | M | U? | - | U? | M | M | M | U? |  |  |  |
| A2A-D4 | Marauder (Lost City) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | U? | M | M | U? | U? |  |  |  |
| A2A-D5 | Sand Maggot and Devourer with eggs and young (Far Oasis, Canyon) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | U? | M | M | U? | U? |  |  |  |
| A2A-D6 | Claw Viper and Salamander (Valley of Snakes) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | U? | M | M | U? | U? |  |  |  |
| A2A-D7 | Sand Leaper, Cave Leaper, Tomb Creeper (Rocky Waste, Dry Hills, Lost City) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | U? | M | M | U? | U? |  |  |  |
| A2A-D8 | Huntress, Saber Cat, Night Tiger, Hell Cat (all four areas but Far Oasis) | MATCH | proven | M | M | M | M | U? | - | U? | M | M | - | U? |  |  |  |
| A2A-D9 | Itchies (Far Oasis) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | U? | M | M | - | U? |  |  |  |
| A2A-D10 | Dung Soldier, Sand Warrior, Steel Weevil (Rocky Waste, Far Oasis, Canyon; Beetleburst row) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | U? | M | M | U? | U? |  |  |  |
| A2A-D11 | Embalmed (Valley of Snakes) | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | U? | M | M | - | U? |  |  |  |
| A2A-D12 | Guardian (Valley of Snakes) | UNTESTED | UNPROVEN | M | M | M | U? | U? | U? | U? | M | M | U? | U? |  |  |  |
| A2A-D13 | Carrion Bird and Undead Scavenger (Rocky Waste, Dry Hills, Far Oasis) | MATCH | proven | M | M | M | M | U? | - | U? | M | M | - | U? |  |  |  |
| A2A-D14a | Slinger and Hell Slinger (javelins) | MATCH | proven | M | M | M | - | U? | U? | U? | M | M | - | U? |  |  |  |
| A2A-D14b | Spear Cat and Night Slinger (pot throwers) | UNTESTED | UNPROVEN | M | M | M | - | U? | U? | U? | M | M | - | U? |  |  |  |
| A2A-D15 | Desert superuniques and mod packs | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | U? | M | M | U? | U? |  |  |  |
| A2B-F1 | Skeleton (skeleton4 Burning Dead, skeleton5 Horror) | MATCH | proven | M | M | M | M | M | - | U? | M | M | M | M | U? | U? | - |
| A2B-F2 | Skeleton Archer (sk_archer4 Burning Dead Archer, sk_archer5 Horror Archer) | MATCH | proven | M | M | M | M | M | U? | U? | M | M | M | M | U? | U? | M |
| A2B-F3 | Skeleton Mage (7 ids: skmage_pois3/4, cold4, fire3/4, ltng3/4) | UNTESTED | UNPROVEN | M | U? | M | M | M | U? | U? | M | M | M | M | U? | U? | M |
| A2B-F4 | Sand Raider (sandraider1 Sand Raider, sandraider3 Invader) | UNTESTED | UNPROVEN | M | M | M | M | M | - | U? | M | M | U? | M | U? | U? | - |
| A2B-F5 | Dune Beast (baboon1) | MATCH | proven | M | M | M | M | M | - | U? | M | M | M | M | - | U? | - |
| A2B-F6 | Huntress (pantherwoman1) | MATCH | proven | M | M | M | M | M | - | U? | M | M | M | M | - | U? | - |
| A2B-F7 | Spear Cat (slinger2) | MATCH | proven | M | M | M | M | M | U? | U? | M | M | M | M | U? | U? | M |
| A2B-F8 | Maggots (sandmaggot1 Sand Maggot, sandmaggot2 Rock Worm) with their eggs, larvae and Coldworm's queen row | UNTESTED | UNPROVEN | M | M | M | M | M | U? | U? | M | M | U? | M | - | U? | M |
| A2B-F9 | Black Locusts (swarm2) | MATCH | proven | M | M | M | M | M | - | U? | M | M | M | M | M | U? | - |
| A2B-F10 | Scarabs (scarab1 Dung Soldier, scarab2 Sand Warrior, scarab3 Scarab) | UNTESTED | UNPROVEN | M | M | M | M | M | - | U? | M | M | U? | M | U? | U? | - |
| A2B-F11 | Mummies (mummy1 Dried Corpse, mummy2 Decayed, mummy3 Embalmed) | MATCH | proven | M | M | M | M | M | - | U? | M | M | M | M | U? | U? | - |
| A2B-F12 | Greater Mummy (unraveler1 Hollow One, unraveler2 Guardian) and Radament (class 229) | UNTESTED | UNPROVEN | M | M | M | M | M | U? | U? | M | M | U? | U? | U? | U? | M |
| A2B-F13 | Claw Viper (clawviper2 Claw Viper, clawviper3 Salamander) and Fangskin | UNTESTED | UNPROVEN | M | M | M | M | M | - | U? | M | M | U? | U? | U? | U? | - |
| A2B-F14 | Desert Wing (batdemon1) | UNTESTED | UNPROVEN | M | M | M | M | M | - | U? | M | M | U? | M | U? | U? | - |
| A2B-F15 | Blunderbore (blunderbore1) | UNTESTED | UNPROVEN | M | M | M | M | M | - | U? | M | M | U? | M | - | U? | - |
| A2B-F16 | Act 2 dungeon superuniques (Radament, Bloodwitch the Wild, Fangskin, Coldworm the Burrower, Fire Eye, Leatherarm) and champions | UNTESTED | UNPROVEN | M | M | M | M | M | - | U? | - | M | U? | U? | U? | U? | - |
| A2C-C1 | Zombie | MATCH | proven | M | M | M | M | U? | - | M | M | M | U? | U? |  |  |  |
| A2C-C2 | Brute | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |  |  |  |
| A2C-C3 | Sand Raider | MATCH | proven | M | M | M | M | U? | - | M | M | M | U? | U? |  |  |  |
| A2C-C4 | Mummy | MATCH | proven | M | M | M | M | U? | - | M | M | M | U? | U? |  |  |  |
| A2C-C5 | Greater Mummy | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |  |  |  |
| A2C-C6 | Skeleton Mage | UNTESTED | UNPROVEN | M | U? | M | M | U? | U? | M | M | M | - | U? |  |  |  |
| A2C-C7 | Wraith | MATCH | proven | M | M | M | M | U? | - | M | M | M | M | U? |  |  |  |
| A2C-C8 | Goatman | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |  |  |  |
| A2C-C9 | Vampire | UNTESTED | UNPROVEN | M | U? | M | M | U? | U? | M | M | M | U? | U? |  |  |  |
| A2C-C10 | Pin Head | MATCH | proven | M | M | M | M | U? | - | M | M | M | U? | U? |  |  |  |
| A2C-C11 | Scarab | MATCH | proven | M | M | M | M | U? | - | M | M | M | U? | U? |  |  |  |
| A2C-C12 | Panther Woman | MATCH | proven | M | M | M | M | U? | - | M | M | M | - | U? |  |  |  |
| A2C-C13 | Panther Javelin | MATCH | proven | M | M | M | - | U? | U? | M | M | M | - | U? |  |  |  |
| A2C-C14 | Sand Maggot | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |  |  |  |
| A2C-C15 | Bosses and uniques of the area (Summoner, Ancient Kaa, Dark Elder, Fire Eye, champions) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | M | M | M | U? | U? |  |  |  |
| A2D-A2D1 | Radament | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | U? | M | M | U? | M |  |  |  |
| A2D-A2D2 | Bloodwitch the Wild and her panthers | UNTESTED | UNPROVEN | M | M | M | M | U? | - | U? | M | M | - | U? |  |  |  |
| A2D-A2D3 | Fangskin and her vipers | UNTESTED | UNPROVEN | M | M | M | M | U? | - | U? | M | M | U? | U? |  |  |  |
| A2D-A2D4 | Beetleburst and the scarab family | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | U? | M | M | U? | M |  |  |  |
| A2D-A2D5 | Leatherarm and the mummy family | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | U? | M | M | U? | U? |  |  |  |
| A2D-A2D6 | Coldworm the Burrower | UNTESTED | UNPROVEN | M | M | M | - | U? | U? | U? | M | M | U? | U? |  |  |  |
| A2D-A2D7 | Fire Eye and the sand raiders | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | U? | M | M | U? | U? |  |  |  |
| A2D-A2D8 | Dark Elder and his zombies | MATCH | proven | M | M | M | M | U? | - | U? | M | M | - | M |  |  |  |
| A2D-A2D9 | The Summoner | UNTESTED | UNPROVEN | M | M | M | - | U? | U? | U? | M | M | U? | M |  |  |  |
| A2D-A2D10 | Ancient Kaa the Soulless | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | U? | M | M | U? | U? |  |  |  |
| A2D-A2D11 | Duriel | UNTESTED | UNPROVEN | M | M | M | U? | U? | - | U? | M | M | U? | - |  |  |  |
| A2D-A2D12 | The Feature Creep (Hephasto row, hcIdx 41) | UNTESTED | UNPROVEN | M | M | M | M | U? | - | U? | M | M | U? | U? |  |  |  |
| A2D-A2D13 | Scarab family mod (every Dung Soldier and scarab) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | - | M | M | U? | - |  |  |  |
| A2D-A2D14 | Mummy family mod (every mummy) | UNTESTED | UNPROVEN | M | M | M | M | U? | U? | U? | M | M | U? | - |  |  |  |
| A2D-A2D15 | Desert Mercenary (Act 2 hireling, class 338) | UNTESTED | UNPROVEN | M | M | - | U? | U? | - | M | M | M | U? | - |  |  |  |

Evidence per cell (tag, count, note) is in the chart file.

## Source sections: deviations, ranked untested layers and work order

The sections below are adapted from our audit notes. Any table row that says U, I, untested or "to build" is UNPROVEN. Each closing step is the work order for that row, in rank order where a rank column exists.

## Act 2 part A, outdoor desert

### Answer in nine lines

1. **Class list (D):** 27 monster ids are named in the Normal `mon` columns of Levels 41 to 46 (28 with `foulcrow3` Black Raptor, which is a Hell column id and in Normal comes out of the Black Vulture Nest), plus 6 spawned ids (`maggotegg1/3`, `maggotbaby1/3`, the nest's raptors) and the two desert superuniques Beetleburst and Dark Elder (class match D, area I). They fall into 15 behaviour families (16 chart rows, section 4).
2. **The shared rule layers match and cover Act 2 (S, V run):** base stats incl. Act 2 populations 242,220 row cases and 85,213 Normal units (levels 2 to 74), 0 differ; wake and think cadence 141,088 and 55,268 cases, 0 differ; melee roll, to-hit, get-hit 100,000 / 100,000 / 100,672 cases, 0 differ; velocity 122,646 cases x 2 seeds, 0 mismatches; mode rate 100,000 and get-hit length 110,836 cases, 0 differ.
3. **Every desert AI think was run in game.exe (V run):** 15 AIs, 1,500 cases each (3,000 for Zombie, Brute, Blood Hawk), 0 differ against upstream `<build>` for 13 of them. At the compared d2d build the night run of 2026-12-04 re-ran Zombie, Brute and Blood Hawk (0 differ) and found the Foul Crow Nest label difference. The other 12 were NOT replayed against the head (think body by I: no commit names them; CI corpus S). That replay is the first night step (section 12).
4. **Verdicts, 16 chart rows: 4 MATCH, 1 DEVIATES, 11 UNTESTED.** MATCH: Crusher, Panther women, Vultures, javelin Slingers. DEVIATES (small): the Black Vulture Nest end label. UNTESTED means a family-specific piece was never differenced: nine ids carry a melee elemental side part (poison, lightning, fire, stamina), six families carry a skill whose effect has no differential (leap, serpent charge, maggot lay and burrow, Fire Hit, Jab, Resurrect, pots).
5. **Open deviations (section 6):** one proven and small (nest label, D1); the rest are U by construction: the elemental side part roll (9 of 27 ids, D2), skill gates and effects (D3 to D5), flight (D6), action frame and fight loop (D7), pack scan reach (D8), Act 2 desert layout and population (D9).
6. **Population is the thinnest layer:** game.exe's own populations for lids 41 to 44 and 46 exist (12 seeds, 137 to 194 units per clear, S areamon-act2); no d2d per-room comparison exists for Act 2 (the Act 1 one covers 4 levels), the outdoor level generator is "0 verified of 102 ported", and Valley of Snakes (lid 45) made 1.1 units on 7 of 12 seeds in the game.exe run, cause U (D9).
7. **Which monsters could make Normal Act 2 easier or harder than the original (I, section 7):** the Leapers (24 percent of desert kills in the logs), Vultures (20), Slingers and pot throwers (16), Panther women (10) and Scarabs (10) carry the weight; each has a layer nobody compared (leap and flight, pots, run-in cadence, pack rally). A guess for hero damage taken: a factor between 0.85 and 1.2, wider than Act 1 because eleven families hold an unrun piece (I).
8. **No PR candidate** (section 9): no d2d deviation was proven with the existing differential in this card.
9. **Bot findings B1..B4** (described, not changed, section 8). **Glossary:** no missing term.

### Deviations and the top 10 ranked

Deviation list d2d vs game.exe at the head (rule on both sides; tag; does a differential exist or could one be built):

| id | game.exe | d2d head | tag | differential |
|---|---|---|---|---|
| D1 | Foul Crow Nest ends with mode 0 and flag 0x20000 (`FUN_005ddfc0(0,0,0)`) | `die` (`thinks/act1.hpp`) | V run 521 of 1,500 (old), 1,018 of 3,000 (head, pace corpus); effect I | yes: `mon_ais_pace.py FoulCrowNest` plus the head replay; the oracle is the act label and the effect list |
| D2 | El side part of a swing: `FUN_005a4f50` writes each El row of the mode as stats (poison times 10, length stat); the record builder rolls it; unit points or 256ths U | `rng.range(min, max)` whole points, inclusive, one roll per matching row with its chance | V read both; U effect (monsterhit D5) | could be built: run `FUN_005a4f50` and the record builder for each of the 9 desert rows (list from `mh_rows.py --el`), 100,000 cases of the physical plus side roll, compare with d2d's `monster_blow` through a `test_combat` entry like `--monster-damage` (`monster_damage.py` is the template: it already runs `FUN_0057b420` / `FUN_0057c1e0`) |
| D3 | Resurrect and Resurrect2 usable only with a corpse target and a clear line (`FUN_005fd470` branch `0x5fd4b9..0x5fd4f5`, mask 0x3c01) | corpse test only, no line test; `usable` fed for two AIs | V read both (monsterskill D1); effect U | could be built: the `mon_shaman_corpse.py` harness (upstream) with a real collision scene; oracle act and seed after |
| D4 | Leap needs a free landing spot at the usable gate (`0x5fd6e9`) and again at the start (`FUN_005d9d50`); Serpent Charge a clear path (`0x5fd5fd..0x5fd668`) | landing found at the start (`ai.cpp:1763`), charge `set_off` result decides (`ai.cpp:1743`); the gate itself is not asked by the think | V read both; U whether the roll sequence differs | could be built: `FUN_005fd470` per scene with the `leap_land_wait.py` rig (it already runs `FUN_005da120`); oracle = skill chosen and seed after |
| D5 | Leaper knockback: record flag 8 set by `FUN_005a54f0` for class 0x4e, 10 subtiles; get-hit replaced by a 15-frame think (45 if stunned) | same numbers in `fight/strike.cpp:972-975` and `ai.cpp:2038` (read), reach comment "2 vs 1" in sk-zero-hit | V read both; U effect | could be built from `FUN_0057cee0` with a Leaper defender (extend `hit_len.py`, kind 1) |
| D6 | **L6** flight of pantherjav (Pierce 1), pots, goospit, mummy2, unholybolt2 | `fight/missiles.cpp` | U | to build (Act 1 item 3 harness `mm_launch` bring-up reused) |
| D7 | **L7** action frame inside a mode and the fight loop of Run 10 to 13 runners | `npc_timing` | U (rate and recovery V run) | to build (Act 1 item 2: `our emulator driver`, never written) |
| D8 | **L12** room scan reach for Scarab rally, kin walk, ally walk, Guardian heal | cell radius | U | to build (extend `near_rooms.py` over populated desert rooms) |
| D9 | **L13** the populated rooms and counts of lids 41 to 46 | `objgroups.cpp` generator on the outdoor level generator | game side V run, d2d side U; lid 45 anomaly U | partly exists: `ms_spawn.py` (game side, our areamon run) and `tools/emu/ms_spawn_cmp.py`, the upstream `spawn_density` per-room test (Act 1, 20 seeds x 4 levels): extend to lids 41 to 46 |
| D10 | pot clouds: `rancidgascloud` as `HitSubMissile1` of `pantherpotgreen`, own record and lifetime | `fight/missiles.cpp:1396-1423` | V read; U record | to build with D6 |
| D11 | Maggot loop (up, down heal, lay, hatch) | `ai.cpp:1749-1760, 2398-2460` | V read | to build: run `FUN_005cb170`, `005cb270`, `005cb300`, `005cb3c0`, `005cafa0` on a populated egg scene (as `ai_spawner_lay.py` does for `FUN_005fb410`) |
| D12 | Fire Hit and Jab hits (`FUN_005cae40`, `FUN_005db2d0`) the S1 damage and S1 side part | `ai.cpp:3852` | V read | to build with D2 (same record builder) |
| D13 | unique and champion runtime effects | handlers in the head | U | to build (Act 1 item 9) |

Ranked by effect on Act 2 kill rate, hero danger and the gate numbers. Weights: share of kills (K, logs) and spawn model (S); both I. Each has a closing step. None has a fork fix branch (no differential was run).

| rank | item | weight | closing step |
|---|---|---|---|
| 1 | **Head replay of the 15 desert AIs** (turns "head by I" into V run for 12 families) | all 16 rows | emulator, existing harness: fresh `mon_ais.py` cases for the 15 AIs, 3,000 each, replayed through the head's own `rules::mon_think` (recipe of `our emulator driver`); oracle: act, pace, effects, seed after. Cheap (about 10 minutes of compile and run) |
| 2 | **L4b El side part** (D2, D12) | 9 of 27 ids: K 27, S 36 percent | emulator: new `our emulator driver` from `monster_damage.py`: `FUN_005a4f50` then the record builder for each row, 100,000 cases; d2d `test_combat` entry; a fork fix only if before > 0 and after 0 |
| 3 | **L13 population of lids 41 to 46 and the lid 45 anomaly** (D9) | every area-based number (areaxp rows, clear time, Paladin slices) | emulator: re-run `ms_spawn.py` for lid 45 on 12 seeds (is the 1.1 a hook failure or a real preset?), then the per-room generator compare; d2d side through `test_room_*` / `objgroups` |
| 4 | **L7 cadence for the fast runners** (Panthers Run 10 to 13, Leapers 8 to 10, Claw Vipers 10 / 12) | K 36, S 26 | emulator: `our emulator driver` as in the Act 1 item 2 (action frame, mode length, next think per class and mode); oracle `npc_timing` and `anim_rate_pct` |
| 5 | **Leaper mechanics** (D4, D5): start spot, knockback, GH replaced by a think | K 24, S 11 | emulator: `FUN_005d9d50` and `FUN_005fd470` on a Rocky Waste scene (`leap_land_wait.py` rig), `FUN_0057cee0` with a Leaper defender |
| 6 | **L12 pack integration** (D8): Scarab rally, Panther kin walk, Marauder ally walk | K 22, S 34 | emulator: `FUN_00619790` and `FUN_005b0d00` on populated rooms vs `near_order` / `kin_near` |
| 7 | **L6 flight and the pot clouds** (D6, D10) | slingers K 16, S 14 | emulator: launch from fixed spots in a real room, compare position per frame and hit frame; the rancidgascloud record |
| 8 | **Maggot loop** (D11) | K 1, S 3 (Far Oasis and Canyon egg fields stall the bot, our notes T1 and nav3) | emulator: the five maggot functions on an egg scene |
| 9 | **Claw Viper charge gate and speed, Guardian raise, Marauder Fire Hit** (D3, D4, D12) | K 3, S 3, high danger per kill in Valley of Snakes | emulator: as D3 and D4 |
| 10 | **Unique and champion runtime** (D13) and status effects (poison, stun) on desert rows | rare kills, the dangerous ones (Beetleburst's pack, Dark Elder's raise) | emulator: one unique per mod, Act 1 item 9; poison and stun differential of `monster_foe_poison.py` family |

## Act 2 part B, dungeons

### Answer in nine lines

1. **Class list (D):** 31 monster ids are named in the `mon` columns of the 17 populated levels (Harem Level 1 holds no monster); they fall into 15 behaviour families, plus the dungeon superuniques as a 16th row (section 2). The `nmon` and `umon` columns hold the same ids, so Nightmare and Hell add no class here.
2. **The rule layers match, and they cover these rows.** Base stats of every MonStats row 242,220 cases and 85,213 real Normal units, 0 differ (V run, S monster-stats-trace; its populations include these levels). Wake and think cadence 141,088 and 55,268 cases, 0 differ. Melee roll, to-hit and get-hit 100,000 / 100,000 / 100,672, 0 differ. Mode rate 100,000 and get-hit length 110,836, 0 differ at the head. Velocity 122,646 x 2 seeds, 0 mismatches (all S).
3. **The think of 17 of the 18 AIs of these families was run in game.exe against d2d: 15 by covmonai2 (1,500 cases each, 0 differ, V run, S) and Skeleton and Skeleton Archer at 3,000 each, 0 differ at the head (Act 1 night run); Skeleton Mage was never run.** Those runs used the older d2d `f8aab0e8`. I compared the think text of 21 AIs with the head by script: 18 are identical, 3 differ only by a renamed helper (`walk0` is `walk_in`), so the old runs hold for the head's think text (V read, `our emulator driver`). The helpers `think_circle` and `think_wander` are unchanged too. A fresh replay on the head is the first night step.
4. **Verdicts (16 rows): 6 MATCH, 1 DEVIATES (Black Locusts), 9 UNTESTED** (section 4). MATCH means stats V run, think V run, head rule by V read, no family mechanic left unrun; UNTESTED means a family mechanic exists whose outcome was ported from game.exe and never run (Sand Raider Fire Hit, Greater Mummy raise, Claw Viper charge, maggot lay and hatch, Desert Wing flight, Blunderbore Smite), or the Skeleton Mage think was never run, or the row is the superunique set.
5. **One deviation found by reading (D1): Black Locusts drain stamina in game.exe (El1 type `stam`, 60 percent of MonLvl damage x 72-90 percent, ElemTypes.txt D) and d2d skips every El row whose type is not fire, lightning, cold, poison or magic** (`monsters.cpp:321`, `combat.cpp:1226`). Direction: EASIER on d2d for Maggot Lair (3.5 percent of the spawn weight, I). The game side is I until a differential runs; the differential is buildable (section 7).
6. **The largest uncertainty is the melee elemental layer (L15, new in this pass):** 18 of the 24 rows that are not Skeleton Mages carry an El row on their swing (Sand Raider Fire Hit 100-130 percent, Claw Viper lightning 5-120 percent, mummy and Hollow One poison). d2d rolls the element in whole points and the game side units are U (monsterhit D5). No differential exists. The Act 2 dungeons are where this matters, because the physical part is often smaller than the element.
7. **The shooters are 38 percent of the spawn weight here, against about 15 percent of Act 1 kills** (Skeleton Archer, Skeleton Mage, Spear Cat, maggots, Greater Mummy; I, section 3). Flight, aim and collision (L6) were never differenced, so the Act 1 top item grows in weight.
8. **No PR candidate** (section 11): D1 has no run on either side yet; nothing was run.
9. **Bot findings B1..B6** (section 10, described, not changed). **Glossary:** no missing term.

### Deviations (d2d vs game.exe), differentials

| id | game.exe | d2d head | tag | differential |
|---|---|---|---|---|
| **D1** | El1 type `stam` (Stamina Drain, ElemTypes.txt D) on a Black Locust swing: the row is written to a stat by `FUN_005a4f50` and the hero's stamina falls on a hit (I: the effect is the game's well known locust drain; the stat writer is not read) | `el_type` takes only fire, ltng, cold, pois, mag (`gamedata_load.cpp:205`), any other type is -2 (`:210`), and the roll skips type < 0 (`combat.cpp:1226`): no stamina is taken | d2d side V read; game side **I**; direction easier | **buildable**: run `FUN_005a4f50` on a spawned swarm2 in mode A1 and read the stat table (stamina drain rows), then run the record builder against a player unit and read stamina before and after (the `mh_rows.py` / `skab_phys.py` runner of monsterhit D1 with a player defender); oracle = stamina in 256ths; d2d side = `rules::monster_blow` extended to read type `stam`, plus a test that takes the stamina |
| D2 | El side parts: min / max written by `FUN_005a4f50`, points or 256ths U (monsterhit D5; the MonUMod rows are `<< 8`, S) | `rolled.range(element.min, element.max)` whole points inclusive (`combat.cpp:1228`) | V read d2d, game side U | buildable (monsterhit D5): `FUN_005a4f50` for a row with an El part, then the record builder, 100,000 cases; oracle = the rolled element in 256ths |
| D3 | L6 missile flight, speed, collision, aim | engine in `ai.hpp` / `fight/` | U | to build (Act 1 item 3; add the Act 2 rows: skbowarrow4 / 5, skmage1-4, pantherjav2, goospit1 / 2, mummy1 / 2, unholybolt1-3) |
| D4 | Resurrect2 usability: `FUN_005fd470` branch `0x5fd4b9..0x5fd4f5`, mask 0x3c01 through `FUN_0064d910`: monsterskill read it as a clear line to the corpse | the head reads it as the corpse's spot open to its pattern (`corpse_place`); the target is the corpse found by `near_order` | two V reads disagree, effect U | buildable: run `FUN_005fd470` with a real collision scene (a wall between caster and corpse, an occupied corpse spot), compare `input.usable` |
| D5 | Greater Mummy corpse search `FUN_005f2a00` over the room list within aip5 | `near_order` over the pack (cell radius, rooms newest first) | V read both; reach U | buildable with Act 1 item 4 (replace the hook that returns "none" in the `mon-wake` harness) |
| D6 | maggot lay, burrow, hatch (FUN_005cb3c0, FUN_005cb270, FUN_005cafa0) positions and counts | ported with the same functions named (`ai.cpp:2395-2457`) | V read both; never run | buildable: run the three do-functions on a spawned maggot and an egg in a real room (the `mm_launch` Blood Moor bring-up); oracle = unit list, positions, flags |
| D7 | Sand Raider Fire Hit, scarab Jab, Claw Viper charge hit, Blunderbore Smite: the S1 or A2 hit with its skill record, stun and knockback | `ai.cpp:2936-3000` (`s1_strike`, `charge_swing`, `foe.stun_ticks`) | V read both; never run | buildable: the monsterskill harness (`msk_*`) already calls the skill functions; add a record dump of the hit and the stun length |
| D8 | Desert Wing flight modes: whether the unit is hittable in S2 / S3 / S4 | think V run; the flags of the modes not read | U | read the mode flags (`mon_bind` family) of `batdemon1` for modes 8 to 10; none yet |

### Ranked: deviations and untested items by effect (top 10)

Effect is weighted by the spawn weight of section 3 (I) and by how much of the family's damage the layer carries. Each has a closing step.

| rank | item | why | closing step |
|---|---|---|---|
| 1 | **L15 + D2 melee side parts** (El rows of F1, F2, F4, F10, F11, F12, F13, F14: about 70 percent of the weight) | Sand Raider Fire Hit (100-130 percent of MonLvl damage), Claw Viper lightning (up to 120 percent), mummy and Hollow One poison are as large as the physical swing; the unit and rounding are U | emulator differential (D2), 100,000 cases; a fork fix only if before > 0 and after 0 on the existing rules |
| 2 | **L6 / D3 missile flight** for Skeleton Archer, Skeleton Mage, Spear Cat, maggots, Greater Mummy (38 percent of the weight) | all untested; the aim comment in d2d (`ai.cpp:2202`) suggests it misses more (EASIER) | emulator: launch from fixed positions in a real room, compare position per frame and hit frame |
| 3 | **D1 Black Locust stamina drain** | easier on d2d for the Maggot Lair (the staff chest level); hero loses no stamina | run `FUN_005a4f50` + the record on swarm2, read the stat and the stamina; then a fork fix under the rule if before > 0 and after 0 |
| 4 | **F12 / D4 / D5 Greater Mummy raise** (11.2 percent, the largest family) and Radament | a Hollow One re-raises mummies and skeletons and heals; direction ambiguous; the corpse search reach and the place test decide how long a pack lasts | emulator: `FUN_005cc960` on a populated corpse; `FUN_005fd470` with a real scene; `FUN_005f2a00` on a room list |
| 5 | **F3 SkeletonMage think** (8.4 percent, never run) | 7 ids; the head's CI holds 48 recorded cases only | add SkeletonMage to the replay (`mon_ais.py` has the address `5f96c0`; `our emulator driver` includes it), 3,000 cases |
| 6 | **F13 Claw Viper charge / D7** (9.5 percent) | charge hit (FUN_005cf900) is the family's main attack; path gate mask 0xc01 | run the skill functions through `msk_*`; oracle = hit record, path result |
| 7 | **L12 pack integration** (kin searches, corpse search, Scarab rally) | the packs of mummies, scarabs and raiders arrive together; reach differs by design | Act 1 item 4 extended to the Act 2 searches |
| 8 | **F8 maggot lay, burrow, hatch / D6** (6.9 percent) | lays eggs that hatch larvae: the count of attackers per clear; buried maggots cannot be hit | D6 differential |
| 9 | **L9 path and door mazes** (the Act 2 dungeons) | S probes show Halls 1, Claw Viper Temple 1 and Maggot Lair 1 stalls (door chains, arrival nook): path or layout | Act 1 item 6 extended; layout oracle for ids 47 to 64 ( has none) |
| 10 | **Think replay on the head for the Act 2 AIs** | turns "text identical, old run 0 differ" into a V run count at the head; cheap | section 13, step 1 (3,000 cases per AI, seed 20261205) |

## Act 2 part C, late Act 2

### Answer in nine lines

1. **Class list (D):** 16 monster ids are named in the Normal `mon` columns of the ten populated Part C levels (Canyon of the Magi 46, Ancient Tunnels 65, the seven Tal Rasha tombs 66 to 72, Arcane Sanctuary 74), plus Duriel's Lair 73, which carries the same list as the tombs but has no population row (one boss, U whether anything else spawns). They fall into 14 behaviour families plus the bosses and uniques row (15 rows, section 5). The superuniques of the area (The Summoner, Ancient Kaa the Soulless, Dark Elder, Fire Eye) are classes of these families; where they stand is a DS1 preset the tables do not hold (U).
2. **The rule layers match, as in Act 1.** Base stats of every row: 242,220 cases and 85,213 real Normal units of Levels 2 to 74, 0 differ (V run, S monster-stats-trace). Wake radius and think cadence 141,088 and 55,268 cases, 0 differ (V run, S mon-wake-trace). Melee roll, to-hit and get-hit 100,000 / 100,000 / 100,672 cases, 0 differ (V run, S monster-attack-trace, monsterhit-trace). Velocity 122,646 cases x 2 seeds, 0 mismatches over every monster row (V run, S fid-monster-move). Mode rate 100,000 and get-hit length 110,836 cases, 0 differ (V run, S the Act 1 night run).
3. **The Act 2 thinks were run in game.exe and equal d2d:** Mummy, Greater Mummy, Sand Raider, Scarab, Panther Woman, Panther Javelin, Pin Head, Sand Maggot 1,500 cases each, 0 differ (V run, S covmonai2-trace, base `f8aab0e8`); Zombie, Brute, Wraith, Goatman 0 of 3,000 each at the compared d2d build (V run, S the Act 1 night run). Two thinks are not clean: Vampire 11 of 1,500 differ, not isolated, and Skeleton Mage was never run (U). The think files of these AIs were moved and refactored after `f8aab0e8`, not changed in rule (V read, section 3); the head's `mon_ais_cases.inc` family holds recorded game.exe cases for these AIs (section 14 lists the counts per AI; S, not re-run).
4. **Verdicts (15 rows): 9 MATCH, 1 DEVIATES, 5 UNTESTED** (section 5). Weighted by the expected unit mix (I, section 4): about 62 percent of late Act 2 units sit in MATCH families, 19 percent in the DEVIATES family, 19 percent in UNTESTED ones.
5. **New deviation, V read on both sides: the mana drain of the Wraith rows.** game.exe's `FUN_005a4f50` writes an `El1 mana` side part of a melee swing into stats 0x3e / 0x3f (jump table `0x5a5444`, entry 6 at `0x5a53c7`), the same stats the Mana Burn mod fills and the melee gate consumes. d2d's loader turns the type into -2 "not damage" (`gamedata_load.cpp:210`) and `monster_blow` skips it (`combat.cpp:1226`), so the Specter and the Apparition (19.0 percent of the late units, every tomb and Arcane Sanctuary) drain no mana in d2d. Direction: d2d EASIER for any mana user. The same hole holds for the Act 1 Ghost and Wraith rows (the Act 1 doc's F14 stays MATCH for the think only).
6. **The risk that remains is in the layers nobody compared:** missile flight and aim (L6), the attack and cast frame loop (L7 integration), pack integration (L12: scarab rally, the Greater Mummy corpse reach, Arcane Sanctuary's 520 units), the Greater Mummy raise outcome, the Vampire casts, the poison and elemental side parts of swings (monsterhit D5), and the runtime effects of unique mods (Ancient Kaa carries Mana Burn, Extra Strong and Lightning Enchanted).
7. **Which monsters could make the late Act 2 easier or harder than the original (I, section 8):** easier on d2d, if anything, through the missing mana drain (D1) and through missile flight (if d2d's shots miss more); harder through packs that rally earlier (scarabs) or corpse searches that reach farther than the original room list. A guess at the size is a factor between 0.9 and 1.2 on hero damage taken, with a mana user's mana sustain the largest single term (I).
8. **No PR candidate** (section 10): D1 is read on both sides but no differential was run (no emulator allowed on this card), so "mismatches before > 0, after 0" is not met.
9. **Bot findings B1..B5** (described, not changed, section 9). **Glossary:** no missing term; "El side part" and "mana drain row" are used as in our notes.

### Deviations (d2d head vs game.exe) and the ranked top 10

Deviation list (rule on both sides; tag; differential):

| id | game.exe | d2d head | tag | differential |
|---|---|---|---|---|
| D1 | El row of type `mana` (ElemTypes row 7) on a melee swing: `FUN_005a4f50` rolls the row's chance (`0x5a5223`, byte compare, a roll of `FUN_0045c390(..., 100)` when below 100), computes min / max at the monster's level (`FUN_006538a0`) and stores them in stats 0x3e / 0x3f (case at `0x5a53c7`, table entry `0x5a53c7`); the melee gate then adds the drain over stats 62 / 63 into the damage record (S mana_burn.py header: `FUN_0057b7d0`, `FUN_0057a8e0`, applied by `FUN_0057aa60`) | type -2 "not damage" at load (`gamedata_load.cpp:210`), `monster_blow` skips `element.type < 0` (`combat.cpp:1226`); only the Mana Burn MOD fills `mana_lo / mana_hi` (`ai.cpp:2999`) | V read both sides (this card); the unit of the stored value (points, as the table code pushes `edi` and `ebx` unshifted, against the mod's `<< 8`) U; effect size U | yes, partly built: `tools/emu/mana_burn.py` (fork tests `test_mana_burn --mana-burn`, game side is `FUN_0057dbf0` / `FUN_0057d4f0` on a monster attacker and a player with 60,000 mana). To extend: cases from the El rows of the wraith rows (chance, min, max at the monster level) instead of `lo hi seed`, run `FUN_005a4f50` mode A1 first. Oracle: the mana lost in 256ths. |
| D2 | Act 2 thinks at the head are the older ones moved (section 3) | same bodies | V read; replay at head not run | yes: `mon_ais.py` / `our emulator driver` (covmonai2) against the head's `rules::mon_think`, plus the pace generator `mon_ais_pace.py` for the AIs that set paces (Panther Woman, Scarab, Greater Mummy, Mummy) |
| D3 | Vampire think: 11 of 1,500 differ | `vampire` (`act1.hpp:354`) | V run, cause U | yes: `our emulator driver`, then the residual list per case |
| D4 | Skeleton Mage think | `skeleton_mage` (`act1.hpp:280`) | never run (U) | yes, to build: add the AI to the generator (covmonai2 dead end 8: "27 monstats rows no hook set") |
| D5 | Greater Mummy raise: game.exe `FUN_005cc960` (life := max, flags 0x4020000, `FUN_00573780`) and the usability gate `FUN_005fd470` mask 0x3c01 at the corpse | `ai.cpp:2473-2487`, `corpse_place` | V read both sides equal; delay, links, who is raised U | yes, to build: run `FUN_005ccb10` / `FUN_005cc960` on a populated corpse, read stats and flags and the mode after `FUN_00573780`; oracle d2d's raise |
| D6 | missile flight, speed, collision, aim for `skmage4`, `pantherjav4`, `goospit3`, `mummy3`, UnHolyBolt, VampireFireball, firehead | `ai.hpp`, `fight/` missile step | U | to build (Act 1 doc item 3) |
| D7 | attack and cast frames, including MonSeq sequences (Smite, Jab, Fire Hit, seq_mummyres, MagottLay) | `npc_timing` + `monster_mode_rate` | rate and recovery V run; action frame D; loop U | to build (`our emulator driver` idea of the Act 1 doc, not built) |
| D8 | pack integration: room list reach for rally, corpse search, dying scan | cell radius | U | to build (Act 1 doc item 4) |
| D9 | El poison and lightning side-part roll (whole points inclusive in d2d, stat code in game.exe; poison length and per-frame rule) | `monster_blow` (`combat.cpp:1226-1234`) | U (monsterhit D5) | to build with D1's harness: Mummy 10 %, Unraveler 25 %, Zombie 50 % poison; Scarab 25 % lightning |
| D10 | unique runtime effects (Mana Burn drain, Lightning Enchanted spark) for Ancient Kaa and champion packs | mod bits and handlers in head | inits V run, effects U | to build (Act 1 doc item 9); the Mana Burn drain is V run (H8) |

Ranked by effect on late Act 2 kill rate, hero danger and the numbers a gate would carry (share from section 4, I). None has a fix branch.

| rank | item | why | closing step |
|---|---|---|---|
| 1 | **D2 re-run of the Act 2 think differentials at the head** (Mummy, Greater Mummy, Sand Raider, Scarab, Panther Woman and Javelin, Pin Head, Sand Maggot, Summoner) with fresh seeds and the pace generator | 8 families with 53 percent of the units rest on a run against a d2d from before the refactors (V read says the rules are unchanged); cheap: turns "S" into V run 0 | emulator, existing harness (`mon_ais.py`, `our emulator driver`, `mon_ais_pace.py`), 3,000 cases each; d2d side = head `rules::mon_think` |
| 2 | **D1 mana drain of the Wraith rows** | 19.0 percent of units, every tomb and all of Arcane Sanctuary; a Sorceress's mana is her only defence in Normal, so the gap is d2d EASIER and makes a mana-based sustain gate look better than it is | extend `mana_burn.py` (D1 above): game side = `FUN_005a4f50` then the melee gate for `wraith3` / `wraith4` at their levels; after the d2d fix (wire `El mana` into `mana_lo / mana_hi`-style drain) 0 mismatches expected; the unit (points against 256ths) is the first thing the run settles |
| 3 | **D3 and D6 Vampire think residual and the four skill records** | 10.4 percent of units (20 percent of Arcane Sanctuary), the biggest hit among tomb casters (fireball, meteor, firewall) | `our emulator driver` residual cases; `mon_missile.py` rows for vampirefireball, firehead and the meteor and firewall records |
| 4 | **D9 poison and lightning side-part rolls** | Mummy 16.5 percent, Unraveler 6.9, Zombie 1.7, Scarab 17.7: poison is the largest slow drain in Normal Act 2 for a hero without resist | `FUN_005a4f50` then the record builder `FUN_0057b7d0` for a poison row and a lightning row, 100,000 cases; oracle d2d `monster_blow` |
| 5 | **D8 pack integration** (scarab rally and charge, Greater Mummy corpse reach, Arcane Sanctuary 520 units) | scarab packs of 4 to 5 charge together; corpse reach decides how many raised mummies a fight has | `FUN_00619790` near-room list against `near_order` on populated rooms of Levels 66 and 74 (extend the mon-wake harness) |
| 6 | **D7 cadence of the sequence rows** (Smite, Jab, Fire Hit, seq_mummyres, MagottLay) | Pin Head Smite stuns a player; a one-frame error in a swing is 4 to 8 percent on the rate | `our emulator driver` idea of the Act 1 doc, now for MonSeq rows |
| 7 | **D6 missile flight and aim** | Horror Mage, Hell Slinger, Unraveler, Ghoul Lord shots; direction unknown | launch at fixed positions in a real room (mm_launch bring-up), frame by frame |
| 8 | **D5 Greater Mummy raise outcome** | raised mummies add kills and hits per clear; direction either way | `FUN_005ccb10` / `FUN_005cc960` on a corpse; mode and delay after `FUN_00573780` |
| 9 | **D4 Skeleton Mage think** (and Act 1's Skeleton Mage, same AI) | 1.5 percent of units, but the only Ancient Tunnels caster | add the AI to the generator, 3,000 cases |
| 10 | **D10 and the placement of Ancient Kaa, Dark Elder, Fire Eye** (and Duriel's Lair population) | Kaa carries Mana Burn (mod 25): the one mod that drains mana at x256 (H8 closed it as a mod); a population run says in which tomb they stand and whether the lair holds non-boss monsters | `ms_spawn.py` on levels 65, 66 to 72, 73 (the Part C row of `LIDS=...`), then the runtime effect differential |

## Act 2 part D, bosses and superuniques

### Answer in nine lines

1. **The list (D):** Act 2 has ten superuniques in SuperUniques.txt (hcIdx 10 to 19): Radament, Bloodwitch the Wild, Fangskin, Beetleburst, Leatherarm, Coldworm the Burrower, Fire Eye, Dark Elder, The Summoner and Ancient Kaa the Soulless, plus the act boss Duriel (no superunique row). Three rows carry the MonStats `boss` flag: Radament, the Summoner, Duriel. "Icehawk Riftwing" is class batdemon3 (hcIdx 25, an Act 3 block) and "The Feature Creep" is class hephasto (Smith AI, level 25, in the expansion block tail): neither belongs to the Act 2 block of the table (section 2). No Horadric Mage exists in the data.
2. **Data and rules layers match (V run, S):** base rows, boss level, life, defence, experience, to-hit and damage records of every one of these rows are inside the 242,220 base-row and 184,064 boss-level cases with 0 real differences (the one family is a sub-point life representation). Wake radius, think cadence, velocity, melee roll: class-wide 0 differences (141,088 / 55,268 / 122,646 x 2 / 100,000).
3. **Every boss think was run in game.exe and equals d2d (V run, S covmonai2):** Duriel 3,000, Summoner 3,000 (both 0 differ), Greater Mummy (Radament, Kaa) 1,500, Mummy (Leatherarm) 1,500, Scarab (Beetleburst) 1,500, Panther Woman (Bloodwitch) 1,500, Claw Viper (Fangskin) 1,500, Sand Raider (Fire Eye) 1,500, Sand Maggot Queen (Coldworm) 1,500, all 0 differ. Zombie (Dark Elder) differed in the pace (649 of 3,000) and the head has the fix (V read). The harness fed the same search results to both sides, so this proves the choice rule, not how d2d finds the corpse or the target (section 4, Q2).
4. **Nothing is a proven deviation of this part.** No d2d fix with a before-and-after count came out of it, so **no PR candidate**. What exists is a list of 13 untested items (D1 to D13), ranked in section 9.
5. **The three that could move gate numbers most** (I, by what they touch): Duriel's own layer (Holy Freeze slow, stun, the sequence skills' frame lengths; the Act 2 gate boss), the Summoner's carried-skill damage (Fire Ball, Glacial Spike, Frost Nova are not compared on the monster path), and the two family mods that sit on EVERY scarab and EVERY mummy of Act 2 (bolt burst on a scarab's hit, poison cloud on a mummy's death; game.exe side read, no differential).
6. **New finding about the mercenary:** game.exe scales a hireling's damage on a `boss` row by DifficultyLevels `HireableBossDamagePercent` (50 / 35 / 25, D, `FUN_0057c060`); d2d has the rule since 2026-11-16 (V read, unit test of its own), but the emulator oracles of the fork stub that function out (`e.stub(.., {0x57c060: 0})`), so it was never compared. On Normal the merc deals half damage to Radament, the Summoner and Duriel (and Andariel). Our bot has no term for it (B3).
7. **Poison unit question (U, I want it closed first):** the Andariel melee poison conversion (min x 10 a frame, duration x 2) was read for her row (33 / 33 / 30). Applied to Radament (181 to 272 over 1,000) or Kaa (123 to 153 over 1,200) the same arithmetic gives thousands of life points, which cannot be the game, so the conversion is not understood for long rows (D3). Every Act 2 mummy has a poison row too.
8. **Merc (section 6):** stats by level, hire and revive prices, think, attack roll, leash and XP share are V run equal (2,940 / 108,000 / 100,000 cases). The two gaps the 2026-11-02 trace named (merc life regeneration, Act 2 auras doing nothing) are closed at the head by V read: `merc_life_regen` and the merc's own aura pulse (Prayer heals owner and merc, Holy Freeze strikes), without an after-differential.
9. **Verdicts (section 4 and the chart file):** of 15 families (12 boss rows, the scarab family mod, the mummy family mod, the Desert Mercenary) 1 MATCH (Dark Elder), 14 UNTESTED, 0 DEVIATES. Bot findings B1 to B6 (described, not changed). Glossary: no missing term.

### Deviations D1 to D13 (d2d against game.exe; none proven)

Format: the rule on both sides, tag, whether a differential exists under `tools/emu` of the fork or can be built (which game.exe code, which inputs, which oracle).

| id | rule on both sides | tag | differential |
|---|---|---|---|
| D1 | family mod 20 (every scarab1 family monster): game.exe `5a2eb0` / `5a2ee0` file event 7 two frames after a mode change into GH or DT, then 8 `buglightning` missiles (row 225) in 4 ways x 2 at its level, steered by `5c9290`, no 10-frame limit; d2d `fight/deaths.cpp:106-131, 227-232` has the same shape ("scarab_due", queued bursts) | V read both; effect U | build: `mon_ais.py` style unit in game.exe: make a scarab1 unit in mode 1, force a hit (mode 3 GH), run the event queue 3 frames, record the missiles made (`59fa30` hooked: count, row, start, level, flags); oracle: d2d's `Fight::boss_events` on the same unit through a `tests/` harness. The steering function `5c9290` is already covered by upstream (Charged bolts wander by index, commit <build>, V run) |
| D2 | family mod 10 (every mummy1 family monster, Leatherarm among them): `5a3800` / `5a2c20`: 4 frames after death, missile 155 `corpsepoisoncloud` at its own spot, level = its level, through `56ecb0`; d2d `deaths.cpp:255` same; the standing cloud's strike rule is a V run (`standing_rehit.py`: one A for corpsepoisoncloud, S) | V read both; cloud damage record U | build: game side run `5a3800` on a mummy unit and read the missile made (level, owner, row); the poison record of row 155 through the existing missile-record oracle (`mm_launch.py` style, covmissiles) at the mummy's level; d2d `rules::missile_poison`. Oracle: the record (rate in 256ths, length) per level 10 to 25 |
| D3 | monster melee poison conversion for a long El1 row: static doc Q14 read `5a5388..5a53b3` (stat 0x39 = min x 10, 0x3a = max x 10, 0x3b = dur x 2) for Andariel's 33 / 33 / 30 (77 life in all). Applied to Radament (181 to 272 over 1,000) the same arithmetic gives 1,810 to 2,720 per frame for 2,000 frames, thousands of life; Kaa 1,230 to 1,530 for 2,400 frames; the Mummy rows (33 over 200) and Zombie (27 to 54 over 400) too. That cannot be the game (I), so the conversion is not what Q14 says for rows of this size, or the unit of the column differs | I (computed), U (rule) | **yes, highest value**: game side `5a5388..5a53b3` and `57b7d0`: run the El row to stats conversion for each Act 2 row (radament, unraveler3, mummy2, zombie5, scarab, claw viper) with the real row loaded (the Andariel R2/S3 design: `fids_rd.py` read, plus a unit made by `57cb00`'s caller), read stats 0x39 to 0x3b and the record `57b7d0` builds; oracle d2d `combat.cpp:1231` (`pair_scaled(roll x 10)`, `dur x 2`). If they differ, this is the first real candidate of the Act 2 audit |
| D4 | the Andariel spray's one extra frame on game.exe (19 against 18, section "dynamic", 215 of 226 windows) comes from her sequence skill (mode SQ rows playing SC). Duriel (seq_durielcharge, seq_durieljab, seq_durielsmite), Fangskin (seq_serpentcharge), Beetleburst (seq_scarabjab), Fire Eye (seq_firehit), Radament (seq_mummyres), Coldworm (seq_maggot*) use the same sequence machinery | U (root cause not found); effect under 1 percent for her, I | build: the fork's `mode_rates.py` frame oracle for a sequence skill: game side `5a7c20` + `5539b0` on a unit of each class, count frames to the end and to each event row; oracle d2d `set_mode` / `mode_ends` (ai.cpp:346-348, 1801-1806); Act 1's `our emulator driver` (pending in monfid1) is the same job |
| D5 | the Summoner's Fire Ball (lvl 5), Glacial Spike (lvl 6) and Frost Nova (lvl 5): d2d takes the damage of a carried skill from Skills.txt at the skill's level (`ai.cpp:371-374` older head), game.exe from the skill's `FUN_0064b860` record with the monster's level and its own synergy rules | U (covmissiles2 "not compared") | build as covmissiles2 recipe C4: game: `59fa30` / `64b860` with a monster owner and skill id 47 / 55 / 44 at level 5 or 6, read min and max per element; oracle d2d `rules::row_damage` for the same. Most valuable single missile check for the Summoner |
| D6 | Duriel's Holy Freeze on the player: game `FUN_005d0920` (do 81) and `FUN_005cedc0` set velocity, attack rate and other_animrate each by `-dm34` at skill level 1, plus cold 2 to 3 every 50 frames in reach `aurarangecalc`; d2d `strike.cpp:246-262` evaluates the same calcs with a zero-level CalcEnv and floors the three stats at -50 (the player's cold floor) | V read both for the code path; value U | `aura_list.py` runs `FUN_005cedc0` already: feed it a monster owner (Duriel row, skill 114, level 1) and compare with `rules::aura_list`; reach through `aura_filter.py`'s companion for `aurarangecalc` |
| D7 | Duriel's stun: El1 stun 100 percent in mode A2, duration 15; Smite (do 150, result flag 8, `FUN_005db2d0` family); game `57aae0` on a player; d2d `monster_blow` stun rule | U (: stun on a monster was not re-run; the player defender never) | build: `57aae0` with a player defender and El1 stun 15 (R2 design of the static doc); the Charge hit (flags 9, calc1 percent more) |
| D8 | the five enchanted or burning hooks on a unique's strike and death: LE bolts (`5a37d0`, `5a29a0`, `5a2ba0`), FE blast (`5a2620`), CE nova, Mana Burn (`5a1f90`), Spectral | V read both (structural); numbers U | the upstream umod harness (`umod_stats.py`, `umod_spawn.py`) ran inits; the hooks need `tools/emu` events with a hooked `59fa30` (as `boss_deaths.py` hooks it) for each: count, rows, levels, timing |
| D9 | Radament and Kaa's corpse and wounded-kin search `FUN_005f2a00` (aip5 squared; lUndead; not a unique; Radament aip5 + 10, uniques too, Normal any undead via `63e990`; then `599420`, his quest's): d2d `greater_mummy` | V read d2d, V read game (upstream `monster-ai.md`); the think replay supplied the search results | build: `mon_shaman_corpse.py` exists for the Fallen Shaman's corpse search (`5f1380`); `5f2a00` is the same kind of callback, with a list of candidate units built by `tools/emu/_monster_world.py` |
| D10 | Bloodwitch's Cursed: `5a2530` 3 in 4 on her seed, Amplify Damage at stat12 / 5 + 1; d2d ai.cpp:2689 melee only, same odds | V read both; seed and level U | build: event type 3 hook with the unit's seed, record the curse made (`5c37c0` family); oracle the d2d unit test |
| D11 | Bestow (do 96, `5cc840`): `lo + rand(hi - lo) %` of the target's life, caller's seed, kept within 1..max; Resurrect2 (do 97, `5ccb10` to `5cc960`): corpse at full life with unit flags 0x4020000; d2d the same by comment | V read both; not run | small: `5cc840` on a unit pair with calc1 and calc2 from the Skills row; `5ccb10` on a corpse |
| D12 | Coldworm: mod 23 poison hit (`5a1e00`), the maggot eggs' rings 1 to 4 (game, `5b23c0`, 2 x calc1 tries) against the nearest free spots (d2d), QueenDeath sequence; d2d `ai.cpp:2960` | V read; not differenced | spawn rings: `5b23c0` with a hooked free-spot finder; poison hit: `5a1e00` stat writes |
| D13 | hireling damage on a boss row: `FUN_0057c060` scales each damage field by `HireableBossDamagePercent` (50 / 35 / 25); d2d `pair_pct`, tested by its own unit test | V read both; never run (oracles stub it) | **yes, cheap**: `monster_damage.py` / `merc_absorb.py` with the stub removed and a boss-flag defender row (MonStats +0xc & 0x40); inputs: hireling attacker, defender rows radament, summoner, duriel, andariel, a plain row as control; oracle: `combat.cpp:1212` `pair_scaled` |

Not deviations, checked and left out: Duriel never casts Charge from the think (aip5 empty, equal on both sides); Radament and Kaa regeneration (zero or removed by hpmultiply); wake and cadence of every row (V run class-wide); the Summoner's `aip` back-off (equal); the monster velocity base 75 percent (closed, C1).

### Ranked list and the top 10 closing steps

Ranking is by effect on the Act 2 route and the gate numbers (I), then by cost. "Gate boss" means the one the quest board must kill.

| rank | item | why it matters | closing step (cost) |
|---|---|---|---|
| 1 | D3 poison conversion for long melee poison | every Act 2 mummy, zombie and two bosses poison the hero; antidote and potion plans in the bot assume a Normal rate that nobody measured for these rows (Andariel B2 of the static doc has the same hole) | emulator: conversion and record builder per Act 2 row (about 1 agent-day, Sonnet; the lab machine at night) |
| 2 | D13 merc damage on a boss | halves (Normal) the merc's share against Radament, Summoner, Duriel; the bot's merc term is one level | remove the stub in `merc_absorb.py` / `monster_damage.py`, add boss defender cases (0.5 agent-day) |
| 3 | D1, D2 family mods on every scarab and mummy | the most frequent Act 2 hooks: a bolt burst on each scarab hit and a poison cloud on each mummy death shape clear time and potion use | one hooked-missile harness for the two events (1 agent-day) |
| 4 | R11 Duriel layer: D6, D7, D4 | the Act 2 gate boss; slow and stun change every swing of the hero | `aura_list.py` with a monster owner, `57aae0` with a player, sequence frame oracle (1.5 agent-days) |
| 5 | D5 Summoner carried skills | his damage per cast decides the Arcane run; Sorceress and Paladin gates | covmissiles2 recipe C4 (0.5 agent-day) |
| 6 | D9 and D11 Radament raise, Bestow | his fight is mostly adds; raise rate and corpse choice decide the fight length | `5f2a00` search and `5ccb10` (1 agent-day) |
| 7 | D8 Lightning and Fire Enchanted hooks | the biggest random danger on any Act 2 unique | hooked missile harness (shared with step 3) |
| 8 | D10 Cursed (Bloodwitch, random) | doubles physical damage taken | seed and level run (0.5 agent-day) |
| 9 | D4 sequence frame length in general (seq skills of Fangskin, Beetleburst, Fire Eye, Coldworm) | at most about 1 percent per skill (I) but it is the one deviation found on a real boss | the shared frame oracle (see step 4) |
| 10 | quest and drill steps: Duriel at the tomb, the Summoner's first think, Radament's death on d2d (section 12 recipe) | none changes a number; they confirm the d2d side of V read items | lab run, one slot, a throwaway hero |

Candidate list for emulator differentials (no run here): D3, D13, D1, D2, D5, D6, D7, D11, D9, D8, D10, D12 in that order. All use the fork's existing harness style (`mon_ais.py`, `boss_deaths.py`, `monster_damage.py`, `aura_list.py`, `mm_launch.py`); none needs the game.

