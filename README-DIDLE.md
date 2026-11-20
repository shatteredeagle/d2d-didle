# d2d-didle: the d.idle fork of d2d

Repository: https://github.com/shatteredeagle/d2d-didle (a standalone repository, not a GitHub fork; upstream is linked below). The upstream `README.md` is kept unchanged next to this file.

This is a derivative of [psi29a/d2decomped](https://github.com/psi29a/d2decomped), the clean-room reimplementation of Diablo II 1.14d ("d2d"). It carries the patches the d.idle project (an idle-play bot for Diablo II) needs to drive and measure d2d headlessly. It is offered to upstream: the maintainer keeps upstream a clean reimplementation until 1.0, so these patches are not expected to merge as they are; fixes that stand alone are sent upstream as normal pull requests.

## What is added over upstream

* Lockstep clock: `--lockstep` and `--time-scale`, with `step`, `clock`, `lockstep` and `timescale` control verbs, so a run is deterministic and faster than real time.
* Dump verbs: read-only JSON of the player, stats, skills, items, quests, UI rectangles, mercenary and time.
* Lab and debug verbs (spawn, give, quest set, mana, states, cast, missile listing and more) for oracle tests against the original game. They are OFF by default and only exist behind `--lab-verbs`.
* `--overlay-dir`: a table row overlay on top of the game data (default off).
* Frame feed (`framefeed`) and `cursor on|off` verbs for a local viewer.
* Item verbs (`caps`, `item equip|unequip|move|identify|drop`, gold deposit/withdraw): ordinary input, no flag, since the 2026-11-20 differential (`tests/input_items_diff_d2d.py`); the merc item verbs and `labels` stay behind `--item-verbs` (off by default; `--lab-verbs` implies it).
* Original d.idle pixel-art window icon and Steam library art (no third-party art).

## What is NOT in it

No Blizzard game data and no Blizzard code: no MPQ, DC6, D2S or table files. You bring your own copy of the Diablo II and Lord of Destruction 1.14d data, exactly as for upstream (`--data /path/to/your/MPQ-folder`). Test cheats stay behind `--lab-verbs` and never go into an upstream pull request without the owner's approval.

## Build

As upstream (C++26 compiler, CMake 3.28+, Ninja, SDL3, OpenAL, zlib, libcurl; see the upstream README section "Build and run"):

```
cmake -S . -B build -G Ninja
cmake --build build
build/apps/d2d/d2d --data /path/to/your/MPQ-folder
```

## Branches and tags

* `didle/rebase-20261115`: the patch set re-applied on upstream main 485fe535 (2026-11-15). Upstream now carries our merged PRs up to #557 (among them #490 warp arrival, #547 clicked warp walk, #530 swing start, #541 block length, #548 get-hit, #553 missile block, #557 big-hit interrupt), so the nearest-free warp walk patches are dropped. Adds on top of rebase-20261114b: item merc-equip / merc-unequip verbs, dump stats hero block and gear sums, the merc live gear list.
* `didle/rebase-20261113`: the whole patch set re-applied on upstream main 73bf565b (2026-11-13). Upstream now carries the Frozen Armor and freeze-resume fixes (#159), the warp arrival rule (#490) and the Zeal action-frame fix, so this branch no longer does; the lab ctrl-click sell is dropped for upstream's own Ctrl sale. Older branches below are kept unchanged for provenance.
* `didle/main` (default branch): the working fork. Tag `didle-overlay-1` = ece607de1832141fdc7867d48b90ee9ac9f398e0 (this README is added on top).
* `didle/lab3-labverbs`, tag `didle-gate2-lab3` = f75816c616c8253930d88277b90936e3eabe3bc8.
* `didle/lab2-freezeresume`, tag `didle-gate2-lab2` = ee5e06d8ef990200b699e61779c64ded1451c33d.

The lab2 and lab3 commits are what the measured Gate 1 and Gate 2 runs were built from, kept for provenance.

## Licence

GPL-3.0-or-later, as upstream. The full text is in [LICENSE](LICENSE). Every added source file carries the SPDX line. Not affiliated with or endorsed by Blizzard Entertainment; Diablo is a Blizzard trademark.
