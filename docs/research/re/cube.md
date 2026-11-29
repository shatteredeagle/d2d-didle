# The Horadric Cube — game.exe 1.14d

The Cube's Transmute: cubemain.txt compiled at load, matched against what
the Cube holds, the outputs made. d2d: `components/rules/items/cube.hpp`
(`compile_cube_input` / `_output`, `cube_recipe`, `cube_match`,
`cube_make`), `World::transmute`, `tests/test_cube.cpp`.

## The button and the packets

- **The panel** (client state 0xe, `FUN_0048edf0`): `PANEL\supertransmogrifier`
  in four quarters (bottom-anchored at the left panel's x, bottom − 0xe0 /
  − 0x30), its grid, the close button (x + 0x113, bottom − 0x41), and the
  Transmute button `PANEL\miniconvert` (frame 0 up / 1 held) at x + 0x90,
  bottom − 0xbc. Its hit box (`FUN_0048a000`): x + 0x90 .. + 0xb8, bottom
  − 0xdf .. − 0xb7. Let go over it while held (`FUN_0048a190`): C→S
  **0x4f** `{u16 0x18, u16 0, u16 0}` (`FUN_00478600`, 7 bytes).
- **Opening**: right-clicking the Cube is an item use (C→S 0x20); the host
  opens it (the player's interaction 4) and answers S→C **0x77** action
  **0x15** (`FUN_004b8cf0` → `FUN_0048a460`: state 0xe). Shutting it sends
  0x4f `{0x17}`.
- **The host** (C→S 0x4f, `FUN_0054c7c0` → `FUN_00568060`): buttons 0x17 /
  0x18 only while the interaction is 4 → `FUN_00566ae0`: 0x17 ends it
  (`FUN_0055fa40`), 0x18 transmutes (`FUN_005665f0`).

d2d: `cmd::Transmute` (wire 0x4f 0x18); a joined game sends the host's
packets (`d2gs::c2s::button`), opens the panel on 0x77 0x15 and sends 0x17
when it shuts.

## The rows (FUN_00669130)

0x148 bytes a row; `DAT_0096d628`, `FUN_0066a1b0(i)` the row.

| off | column |
|---|---|
| +0 / +1 / +2 | enabled, ladder, min diff |
| +3 | class (ama..ass, −1 any) |
| +4 / +8 / +0xc | op, param (a stat name or number, `FUN_006690e0`), value |
| +0x10 / +0x12 | numinputs, version |
| +0x14 + 8i | input i (7) |
| +0x4c + 0x54k | output k (3: output, output b, output c) |

**An input** (`FUN_00668600`, 8 bytes): u16 flags, u16 the item (Items
index; 0xffff "any") or type, u16 a named unique / set row + 1, u8
quality, u8 qty. The head: "any"; four letters or fewer, an item type
(tried first, flag 2) or an item code (flag 1); else a UniqueItems index
name (flags 0x41, quality 7) or a SetItems one (0x41, quality 5). Then
`qty=N`, `low nor hiq mag set rar uni crf tmp` (quality 1..9), `nos` 4,
`sock` 8, `eth` 0x10, `noe` 0x20, `upg` 0x80, `bas` 0x100, `exc` 0x200,
`eli` 0x400, `nru` 0x800; an unknown word ends the list.

**An output** (`FUN_00668a90`, 0x54 bytes): u16 flags, u16 item / type,
u16 named row + 1, u8 quality, u8 qty (or sockets), u8 kind (1 Cow Portal,
2 Pandemonium Portal, 3 Pandemonium Finale Portal, 0xfc an item code
(tried first), 0xfd a type, 0xfe useitem, 0xff usetype), +9 lvl, +0xa
plvl, +0xb ilvl, +0xc three prefixes, +0x12 three suffixes, +0x18 five
mods of 12 bytes (u32 property, u16 param, s16 min, s16 max, u8 chance).
A unique's name: flags 8, kind 0xfc, quality 7, its lvl into ilvl; a set
item's the same with quality 5, and nothing parsed after it. Words: `qty=`,
`pre=` / `suf=` (up to three each), a quality word, `eth` 4, `sock=N` 2
(N in the qty byte), `mod` 1, `uns` 0x10, `rem` 0x20, `reg` 0x40 (kind
usetype), `exc` 0x80, `eli` 0x100, `rep` 0x200, `rch` 0x400.

1.14d's enabled rows: op only 28 (the quest item's difficulty); outputs 79
codes, 46 usetype, 18 useitem, the three portals; one name ("The Stone of
Jordan", an input).

## Which row (FUN_005665f0)

Rows in order: enabled (or the debug flag), ladder only in a ladder game,
version < 100 or an expansion game, min diff ≤ the game's, class −1 or the
player's, numinputs == the items in the Cube (`FUN_00564fd0`: location 3),
the row op 1..14 (the date: day of month in param..value, day of week;
the player's stats against value >> statshift); then every input
(`FUN_005658c0` → `FUN_00565010`). The first that takes is made
(`FUN_00565ab0`) and the search ends.

**An input** (`FUN_00565010`), over the Cube's items in the player's list
order, each item used once (a 48-entry used list): the item (exact class;
with `upg` its code's tier or one under it: the item normcode takes a
normcode input, ubercode norm / uber, ultracode all three) or the type
(`FUN_00629bb0`); the quality; the named row (`FUN_00629da0`); `nos` /
`sock` (socketed or not), `noe` / `eth`, `bas` / `exc` / `eli` (the item is
its base's normcode / ubercode / ultracode), `nru`; op 28: a questdiffcheck
quest item made in this difficulty or later (stat 0x164); the first input,
when output a is usetype / useitem with `sock`, an item that can hold
sockets (`FUN_0062bc20`); the first input's row op 15..27 (its stats). The
first input also feeds all three outputs, by **output a's** flags: its
ilvl, the item (for `mod`, usetype, useitem), usetype's base (output a's
`exc` → ubercode, `eli` → ultracode, when the version allows). It takes
when the count is exactly qty (1 if none), or at least qty once a
stackable item matched.

## What it makes (FUN_00565ab0)

Each output:

1. **Level**: lvl; else plvl% of the player's level + ilvl% of the first
   input's ilvl (each `x * pct / 100` with overflow care), 1 .. MaxLvl
   (experience.txt's, 99).
2. **Kind**: a portal (1..3) through the table at 0x6e11c8: 1 the Cow
   Portal (`FUN_00594140`: d2d's rules::CainQuest::cow_portal_opens), 2 and
   3 the Pandemonium portals, a bare `return 0` in 1.14d (`FUN_00594270`,
   `FUN_00594280`; the event was realm-only). A portal that returns 0 makes
   nothing and the inputs stay; one made takes them. Without `mod`:
   useitem copies the input (`FUN_0055a2a0`, its socket contents kept
   unless `uns` / `rem`; `tmp` quality gets new names, `FUN_005c1bc0`);
   else a new item (`FUN_00558d90`): usetype's base (with `reg`: the input's
   quality and named row, a unique not yet found reserved), the code, or a
   type's random item (`FUN_00565930`: from a random Items row on the game
   seed, one lap of spawnable, version-allowed rows of the type up to the
   level, ≤ 256, one of them on the game seed); the quality, the level,
   the named row, the forced prefixes / suffixes, `sock` without a count /
   with one (creation flags 0x10 / 8), `eth` (4, else 2). With `mod`: the
   input copied, its class changed to the kind's, re-made (`FUN_00557ab0`).
3. `rem`: the socketed items come out as their own items (`uns` drops them).
4. **Mods** 1..5 (a property ≥ 0): a chance 1..99 rolls rand(100) on the
   item's **unit** seed (unit+0x20 / +0x24 at 0x566204; applied when the
   roll ≤ the chance); `FUN_00660240`, whose values draw on the item's own
   seed (`FUN_0065e9e0` → `FUN_00627d90`). A new item's streams carry on
   from its making; a copy's unit seed restarts from the fingerprint and
   its own seed is the fresh one `FUN_00555230` drew off the game seed (V
   read, 2026-11-28). After each mod `FUN_00660240` calls `FUN_0065e4d0` when
   the item is ethereal: its x1.5 again (defence; a weapon's base damage
   stats 0x15..0x18, 0x9f, 0xa0), so an ethereal armor socketed here gains
   another half of its defence per mod (V read; V run, `drops.py cube` on
   rows 123..126).
5. `rep`: a stack refilled to min(qty, its max); durability to its max
   (stat 0x48), or the broken flag cleared (`FUN_0055f900`). `rch`: charges
   (`FUN_0055fe80`).
6. Without `sock`: qty= on a stackable item, min(qty, its max). With
   `sock=N`, when it has no sockets yet and isn't socketed: N, at most
   `FUN_0062bc20`; magic / tempered at most 3, set / rare / unique /
   crafted 1.

Then, if anything was made: every item in the Cube goes (`FUN_00564f30`),
the player's event (`FUN_00553380`), and each new item into the Cube
(`FUN_00560200`), else on the ground by the player (`FUN_00555600`). The
Horadric Staff ("hst") calls `FUN_0059e5c0` (record 9 data+0x2a, the part
counts, quest 10 bit 11); Khalim's Will ("qf2") `FUN_005b86e0`.

## Base upgrade (`mod`): what is kept

Output a with `mod` (`useitem,mod,exc` / `eli` rows: a unique or rare weapon or
armor to its exceptional / elite base) at `FUN_00565ab0` 0x565d55..0x565e44.
Tags: V read = disassembly (capstone, game.exe 1.14d), V run = game.exe's
own code run in the emulator image (upstream `drops.Oracle(items=True)` stat
hooks, `FUN_00557ab0` called as the cube calls it), S = D2MOO (read only,
nothing copied), I = inferred, U = unverified.

The sequence, per output (V read):

1. `FUN_0055a2a0(game, input, 0, newItemFlag)` is a **save and reload**:
   `FUN_006313e0` serialises the input (d2s item format, extended data on),
   `FUN_00558cb0` makes a fresh item unit (`FUN_00555230`: new seeds off the
   game seed) and `FUN_0062e430` / `FUN_0062cbe0` parse the bytes back into
   it; every socketed item is copied the same way (loop 0x55a3a0, inserted
   by `FUN_00562660`). The copy gets flags 0x80000 and 0x2000 on and the
   quest-item replenish stat bookkeeping (0xfc / 0xfd).
2. The copy's class word (unit+4) is set to the kind's class (`exc` /
   `eli` base, 0x565e09).
3. `FUN_00557ab0(game, args=NULL, qualityToo=0)`: with args NULL and flag 0
   the quality tail `FUN_00557450` is **not** run (0x557e21..0x557e41), only
   the base stats below are set.

What survives and what is redrawn:

- **Kept (V read, round trip through the d2s format; `FUN_0062e430` zeroes
  the affix words 0x32..0x42 then `FUN_0062cbe0` reads them back)**:
  quality, unique / set / rare-name / prefix / suffix ids, item level, the
  ethereal and identified flags, **sockets (stat 0xc2, count) and the socketed
  items**, every property in the item's list (affix and unique mods,
  enhanced defence, `item_maxdurability_percent`, ...). `FUN_00557ab0` never
  writes stat 0xc2 and nothing re-checks the new base's socket cap (V read; S:
  same in D2MOO). Ethereal flag kept (0x400000).
- **Defence (armor, shield) redrawn (V run)**: stat 0x1f is *set* (not added)
  to `min + rand(max - min + 1)` of the new base's `minac..maxac`
  (`FUN_00556360`, one draw on the item's unit seed, unit+0x20). Run on
  cap -> xap: 51, 49, 53 (xap is 45..53); buc -> xuc: 47, 45, 49 (xuc 41..49).
  Block (stat 0x14) and the armor speed penalty (0x43) are set from the new
  base too; weapons: `FUN_005563d0` sets the damage stats 0x15..0x18 (and
  the rest it lists) from the new base, stat 0x44 the speed (V read).
- **Durability redrawn, ratio NOT kept (V run)**: max (0x49) = the new base's
  durability; current (0x48) = `dur/2 + rand(dur/2)` (one draw, modulo),
  capped 255. Old current/max is discarded. Runs: hax -> 9ha (28): 21, 24, 17;
  xuc (68): 61, 58, 39. Mods like `item_maxdurability_percent` stay in the list
  and apply on top (V run, hook `maxdur`).
- **Ethereal bonus is LOST, the flag stays (V read + V run)**: the +50 percent
  on defence (and on weapon damage, stats 0x15..0x18) and the halved
  durability are written only at creation by `FUN_00556ca0` /
  `FUN_0065e4d0`, which nothing in the parse or the mod path calls
  (`FUN_0062cbe0` has no call to either). The redraw above is a plain `set`,
  so an ethereal item comes out ethereal-flagged with a normal-range
  defence, full durability (not halved). Run: cap eth: before 4/6/7 (x1.5 of
  3/4/5), after the upgrade 51/49/53, no x1.5. The in-game display of an
  "Ethereal" label with plain defence is therefore expected game.exe
  behaviour (I: not observed live).
- **Stack / quantity**: a stackable (throwing) base gets stat 0x46 redrawn from
  the new base's min..max stack (`FUN_006289f0` path, 0x557c8d; V read, not
  run). Non-stackables: untouched.
- **Seeds (V read)**: the copy's *unit* seed (unit+0x20, the one defence,
  durability and the output-mod chance rolls all draw from) is re-initialised
  from the **fingerprint** (unit+0x28, the 32-bit value serialised by
  `FUN_0062fff0` at 0x6302cf and read back at 0x62cd09..0x62cd16, which calls
  `FUN_00650e40` on unit+0x20). So the copy's stream restarts at the input's
  *initial* seed, not its current state. Order of draws on that stream: armor:
  durability (one), defence (one); weapon: quantity if stackable, durability
  (one); then the output's mods 1..5 (`FUN_00565ab0` 0x5661f0: a chance 1..99
  draws `rand(100)` on unit+0x20 / 0x24, applied if roll <= chance). The
  *own* seed (data+4, `FUN_00552e90`) is fresh off the game seed and unused by
  this path (V read: `FUN_0062cbe0` never writes it; the cube never reads it).
  The same item therefore always redraws the same defence / durability (V run
  with the seed re-initialised from the fingerprint as above).

What G5b (d2d `cube_make`, `mod`) must do, per output: keep everything in the
copy; set class; then for armor `def = minac + rand(maxac-minac+1)`, set block
and armor speed; for weapons set the damage stats and speed from the new base;
`dur = dur_base`, `cur = dur/2 + rand(dur/2)` (no ratio, no ethereal halving);
no ethereal x1.5 on defence or damage; redraw a stackable's quantity; draw all
of these, then the output mods' `rand(100)` chances, from the one stream the
input's fingerprint restarts (unit seed, not a fresh seed).

Done in d2d (`cube_make`, branch itemgen-upgrade): the class set to the
tier's base, two game-seed draws per copied unit (the item and each
socketed item), the unit seed restarted from `Item::uid`, armor durability
then defence (weapons: stack, durability) redrawn, the ethereal flag kept
without its bonus. Checked against game.exe's `FUN_00557ab0` (args NULL,
quality step off) in the emulator on xap, xuc, uap, xtp, 9ha, 7wa, xrs,
200 fingerprints each: defence and durability equal (1400 / 1400). Block,
speed and a weapon's base damage aren't kept on d2d's item.

Open (U): required level / strength are read from the new base table at query
time (I: no stat is stored); the exact `FUN_00472280` / `FUN_0045c3e0`
upper bound (the samples sit in [dur/2, dur-1] and [min, max]); the order of
the armor block / speed writes against the draws (they do not draw).

## Dry run (`cube make`)

`rules::cube_dry` runs `cube_recipe` and `cube_make` on parsed copies of
recorded items with two private seeds and no found-uniques list, so the
game seed, the hero and the found list never move (the devctl verb `cube
make`, docs/control_channel.md). A row is deterministic when every output
is `kCode` with no flags, no mods, no `pre=` / `suf=`, no named row and
quality none or `nor`, and the two runs make equal items: in 1.14d's
table that is the gem and rune upgrades (V by tests/test_cube_make on
synthetic rows; U on the full cubemain until a live run). A gem's quality
step does draw on the new item's own seed (stand_quality), but its type is
always normal, so the item does not depend on it. Every other row (sockets,
rerolls, crafted, upgrades, portals) answers `det=0` and no item: a random
result must be rolled once and stored with its seed, which this verb does
not do. The transmute's own leniency stays: d2d runs a transmute without a
Cube in the pack (World::transmute reads the Cube panel only), so the verb
takes `owned=` from its caller instead of checking.

## Gaps

d2d makes the items through `generate_item` with game.exe's rare and
crafted rolls, the forced `pre=` / `suf=` and the creation flags
(drops.md "Crafted, forced rows, creation flags"; `drops.py cube` equal
on the socket, forced and crafted rows); `mod`'s new block and speed
aren't kept; op 28's
difficulty stat isn't checked; the auto placement is d2d's first fit. A
valid recipes play `cursor_convert_ready`, then a successful transmute plays
`cursor_convert_item`. Checked live (devctl, 2026-10-11): the Horadric Staff (bit 11) and
three chipped rubies → a flawed ruby.
