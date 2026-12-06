# Brief: working from the monster fidelity matrix

For an agent picking up d2d fidelity work. Written 2026-12-06. The tags and layers are defined in [README.md](README.md).

## What it is

A per-act audit of how d2d's monsters behave compared with game.exe 1.14d.
- **Where:** repo `shatteredeagle/d2d-didle`, branch `didle/fidelity-docs`, folder `docs/fidelity/`.
  - `README.md` explains the tags and how the matrix was made. Read it first.
  - `act1.md` .. `act5.md` (Normal difficulty) each hold a **State** line with verdict counts, a **deviation table** (one row per monster family), an **Updates** section, and the original audit's deviation list, ranked open layers and work order.
  - `data/act1-fidelity-chart.json` .. `data/act5-fidelity-chart.json` hold the same table, machine-readable. The markdown table and the JSON must always agree.
- **Layers (table columns):** stats, think, wake, melee_roll, cadence, missiles_flight, status_effects, regeneration, velocity, special, uniques_champions.
  - Cells: M matches, D deviates, U untested, `-` doesn't apply.
  - A trailing `?` marks a cell that is UNPROVEN.
- **Verdict per family:** MATCH, DEVIATES or UNTESTED. A family with an open family-specific layer, usually `special`, stays UNTESTED.
- **Evidence tags:**

| Tag | Meaning |
|---|---|
| V run | game.exe's own code run in the emulator against d2d, with counts |
| V read | read in the disassembly or the d2d source |
| S | an existing trace, not re-run |
| D | from the data tables |
| I | inferred |
| U | unverified |

  Only V run rows with counts can back an upstream PR, and only after an address-anchored proof (upstream AGENTS.md).

## Pulling work

1. **Find candidates.**
   - The best ones are a row's DEVIATES cells, then each page's "Deviation list" and "Ranking of the open layers", then UNTESTED cells.
   - **Treat every row as a lead, not a fact.** The matrix compared upstream main plus fork changes, and some rows were wrong. On 2026-12-06:
     - "Arach charge is a run" was really the oracle mislabelling a walk.
     - "FetishAura missing" turned out to be a skill 1.14d never casts.
   - Re-read game.exe and current upstream before you act.
2. **Check nobody has it.**
   - Read the page's **Updates** section and its "In progress" lines (below).
   - Search upstream: `gh issue list -R psi29a/d2decomped --state all --search "<FUN_ address or name>"`, the same for `gh pr list`, and `git log origin/main -S'<FUN_...>'`.
   - Read the comments of any matching issue: the maintainer sometimes claims an issue ("Taking this one") and fixes it on main himself.
   - Check again just before you push.
3. **Claim it** before you start (see "Updating the matrix").
4. **Do it** with upstream's `AGENTS.md` pipeline:
   - the oracle (`tools/emu`) first;
   - then the fix with a test that fails without it;
   - then clang-tidy, `pr_guard` and the full ctest with the game data;
   - then an independent verifier;
   - then the PR.
   - If a finding won't be fixed now, file it as an upstream issue (one problem per issue, addresses cited) and link it from the matrix.

## Updating the matrix (so work isn't duplicated)

Work in a checkout of `didle/fidelity-docs`, and `git pull` before every edit.

- **Claim.** In the page's `## Updates` section, under today's date heading, add one line and push it at once:
  `- **In progress (agent name, date):** <row id / item>: <what you're doing>.`
  Remove or replace it when you finish or stop.
- **On a result, update all four places in one commit:**
  1. **The table row in `actN.md`:** cells and verdict. Set the proof column to `proven` or `UNPROVEN` to match the verdict.
  2. **The family in `data/actN-fidelity-chart.json`:** `verdict` and `layers.<layer>.value / tag / count / note`. Keep the file's indent and order so the diff stays small, and check it parses (`python3 -c "import json; json.load(open(...))"`).
  3. **The State line's verdict counts,** marked "(updated YYYY-MM-DD, see Updates)".
  4. **A line in `## Updates`** under today's date. Give the row id, what changed, the evidence tag, counts, game.exe addresses, and the upstream issue or PR number ("fixed upstream in PR #N, merged DATE"). Corrections to an old row say why the old row was wrong.
- **Don't rewrite the original audit prose** below the table. Correct it through the Updates section.
- **Commit and push:** commit as the owner (`shatteredeagle <26069301+shatteredeagle@users.noreply.github.com>`, trailer `Agent: <tool>`) and push to `didle/fidelity-docs`. If the push is rejected, pull with rebase and merge your rows; never force-push.
- **Licence rules:** these pages are public, GPL, and meant for upstream. Names, addresses, counts and short descriptions only. No game data, no table contents, no decompiled code, no private hostnames or paths.

## State on 2026-12-06 (see each page's Updates)

- **Act 1:** Arach closed (upstream #972). The dying scan is fixed (#978). The near lists match. The Countess's fire wall point is fixed (#978). Open: the Foul Crow Nest label, the Fetish back-off (13 to 14 of 3,000), D5 Blood Raven per-spawn bow damage, and 1 unexplained case in 23,000 missile flights (cr_arrow4 beside a size-3 foe).
- **Act 3:**
  - The FetishAura row is corrected: never cast, no deviation.
  - Mosquito do 107 is confirmed missing, filed as upstream #988, and not ported. Its record fields need an emulator run first; that's the next item.
  - Still open: the El side parts (mana, stamina, stun) dropped on hits (D3), the Council and Mephisto skill records (D7), and the Wisp and Wraith rows.
- **Acts 2, 4 and 5:** not yet worked from this matrix.
