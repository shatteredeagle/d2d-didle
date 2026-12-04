#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""`debug doors [level]` (bot card doorsverb): the doors of the current level AND of the levels linked past its edges, read-only.
Usage: doors_d2d.py <path-to-d2d>. Checks, on the Cathedral (33) with the Inner Cloister (32) linked 34 cells south, fixed seed:
  rows          every row has 20 tab fields; the footer reads `ok doors=<n> total=<n> truncated=<0|1> owners=<id>:<n>,...`
  owners        the Cathedral lists its own doors (via=self) and the Inner Cloister's (via=near), each owner once per door
  neighbour     the Inner Cloister's door to the Cathedral (class 25, 9x1, row of that level) is owned by level 32 and pairs with 33
  differential  the built own doors equal `debug objectlist` (operate_fn 8): class, cell, mode, npc index
  filter        `debug doors 32` keeps only that owner; a level that is not linked answers 0 rows
  built         after `debug warp` beside the edge the neighbour's door is built (npc >= 0), its room up, mode NU
  read-only     two reads are equal; answers without --lab-verbs
  control       from the Inner Cloister the same door is operated by `cmd interact <npc>`: its mode goes ON
`debug goto` / `debug warp` are SETUP only. Skips without MPQs."""
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
d2d = sys.argv[1]
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "vault_verbs_d2d.py")).read()
head = src.split("VERBS = [")[0].replace("d2d = sys.argv[1]", "")
exec(compile(head, "vault_head", "exec"))   # Session ...; skips (77) without MPQs
failures = []
def check(cond, what):
    print(("ok: " if cond else "FAIL: ") + what)
    if not cond:
        failures.append(what)
def doors(s, arg=""):
    text = s.cmd(("debug doors " + arg).strip())
    lines = text.rstrip().splitlines()
    assert lines and lines[-1].startswith("ok doors="), text
    rows = [l.split("\t") for l in lines[:-1]]
    return rows, lines[-1]

s = Session(["--lab-verbs"], name="Dr", cls=3, seed=238)
try:
    r = s.cmd("debug goto 33")
    check(r.startswith("ok"), "goto 33: " + r.strip())
    time.sleep(2.0)
    rows, foot = doors(s)
    check(all(len(r) == 20 and r[0] == "door" for r in rows), "every row has 20 fields")
    check("truncated=0" in foot and f"total={len(rows)}" in foot and "owners=" in foot, "footer: " + foot)
    own = [r for r in rows if r[1] == "33"]
    near = [r for r in rows if r[1] == "32"]
    check(own and all(r[2] == "self" for r in own), f"{len(own)} Cathedral doors, via self")
    check(near and all(r[2] == "near" for r in near), f"{len(near)} Inner Cloister doors, via near")
    link = [r for r in near if r[5] == "25"]
    check(len(link) == 1 and link[0][11] == "9x1" and link[0][19] == "33", f"the Inner Cloister's door to the Cathedral is owner 32, class 25, 9x1, pair 33: {link}")
    built = [r for r in own if r[14] == "1"]
    objs = [l.split("\t") for l in s.cmd("debug objectlist").splitlines() if l and not l.startswith(("room", "ok"))]
    eng = {(int(o[0]), o[1], o[5]) for o in objs if o[4] == "8"}
    mine = {(int(r[3]), r[5], r[13]) for r in built}
    check(eng == mine, f"built own doors equal debug objectlist: {sorted(mine)} vs {sorted(eng)}")
    only, _ = doors(s, "32")
    check(only and all(r[1] == "32" for r in only), f"debug doors 32: {len(only)} rows, all owner 32")
    none, foot2 = doors(s, "99")
    check(not none and "doors=0" in foot2, "an owner that is not here answers 0 rows: " + foot2)
    a, _ = doors(s); b, _ = doors(s)
    check(a == b, "two reads are equal")
    s.cmd("debug warp 14.2 32.5")
    time.sleep(1.5)
    after, _ = doors(s, "32")
    link2 = [r for r in after if r[5] == "25"]
    check(link2 and link2[0][14] == "1" and link2[0][3] != "-1" and link2[0][16] == "1" and link2[0][13] == "NU", f"beside the edge the neighbour's door is built, room up, NU: {link2}")
    r = s.cmd("debug goto 32")
    time.sleep(1.5)
    s.cmd("debug warp 10.3 2.2")
    time.sleep(1.5)
    me, _ = doors(s, "32")
    door = [r for r in me if r[5] == "25"][0]
    check(door[2] == "self", "from the Inner Cloister the same door is via self")
    s.cmd("cmd interact " + door[3])
    time.sleep(3.5)
    me2, _ = doors(s, "32")
    check([r for r in me2 if r[5] == "25"][0][13] == "ON", "cmd interact opens it from its own level (mode ON)")
finally:
    s.close()
s2 = Session([], name="Dr", cls=3, seed=238)
try:
    r = s2.cmd("debug doors")
    check("lab verbs off" not in r, "answers without --lab-verbs: " + r[:40].strip())
finally:
    s2.close()
sys.exit(1 if failures else 0)
