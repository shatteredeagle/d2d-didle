# Fidelity notes: game.exe 1.14d against d2d

> Status: working notes, dated 2026-12-06. Rows marked UNPROVEN are leads, not claims. Nothing here has been posted to upstream.

## What this is

These pages compare the behaviour of monsters in the original Diablo II Lord of Destruction 1.14d executable (game.exe) with d2d, the clean reimplementation in this repository. There is one page per act (Normal difficulty) and one machine-readable chart per act:

| act | page | chart |
|---|---|---|
| 1 | [act1.md](act1.md) | [data/act1-fidelity-chart.json](data/act1-fidelity-chart.json) |
| 2 | [act2.md](act2.md) | [data/act2-fidelity-chart.json](data/act2-fidelity-chart.json) |
| 3 | [act3.md](act3.md) | [data/act3-fidelity-chart.json](data/act3-fidelity-chart.json) |
| 4 | [act4.md](act4.md) | [data/act4-fidelity-chart.json](data/act4-fidelity-chart.json) |
| 5 | [act5.md](act5.md) | [data/act5-fidelity-chart.json](data/act5-fidelity-chart.json) |

Each act page has a state summary, a deviation table with one row per behaviour family and one column per layer (stats, think, wake, melee roll, cadence, missile flight, status effects, regeneration, velocity, special skills, uniques and champions), the ranked list of layers nobody has compared yet, and the work order that closes them. Where the original audit notes had a longer section, it is carried over after the table; references such as "section 9" point to the original notes, which are not published here.

Agents picking up work from these pages: read [agent-brief.md](agent-brief.md) first (how to pull an item, claim it, and update the rows and charts so work isn't duplicated).

## How to read the tags

Every claim carries one tag.

| tag | meaning |
|---|---|
| V run | game.exe's own code was run in an emulator against d2d's code on the same inputs, and the counts are cited |
| V read | read in the disassembly (a `FUN_` address) or in the d2d source (file and line) |
| S | an existing trace or proof, not re-run for these pages |
| D | derived from the game's data tables; no table content is reproduced here |
| I | inferred |
| U | unverified |

Layer values: MATCH (compared or read and equal), DEVIATES (a difference was found), UNTESTED (not compared, or only partly compared), NA (the layer does not apply to the family).

UNPROVEN means a row or cell is UNTESTED, or carries the tag I or U. UNPROVEN rows are included so that someone can pick them up. They are todo rows. Only rows tagged V run, with counts, are strong enough to build a pull request on, and only after an address-anchored proof as described in AGENTS.md.

## How it was made

For each family of monsters, game.exe's own functions were run in an emulator on generated cases (several thousand per behaviour, fixed seeds) and the result was replayed through the matching d2d rule. Rule layers that were run and equal are MATCH. Layers that were not run are UNTESTED, and the work list says what would run them. Oracle script names that appear in the tables are emulator drivers; the ones that are not in `tools/emu` of this tree are not published here. The compared d2d build was upstream main plus fork changes, so a few findings may already be fixed in current upstream.

## Licence and data

These notes are released under the GPL-3.0-or-later, like the rest of this tree. They contain names, addresses, counts and short descriptions only. They contain no game data, no MPQ content, no game.exe bytes, no decompiled code and no table contents. Addresses are used as evidence the way AGENTS.md allows.
