#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""`debug warptriggers` (K1, ADR 0022 of the bot repo): the trigger areas of the level's warps, read-only.
Usage: warptriggers_d2d.py <path-to-d2d>. Checks, on the Blood Moor (2), the Den of Evil (8) and Cave Level 1 (9), fixed seed:
  table         warp count, destination and tile-unit subtile equal the engine's own `debug warps` table, 0 differences; the
                `debug warps` click cell lies in the verb's click set
  engine        for up to 6 listed click cells per warp, a real `cmd move` onto the cell from a listed reach cell takes the warp
                (the level becomes the destination); for 6 cells just outside the set (a neighbour of a run's end) it does not
                (0 differences); a cell is the subtile centre (x + 0.5) / 5
  read-only     answers without --lab-verbs (allow-list) and `state` + `debug warps` + `debug presets` + the verb itself are equal
                before/after repeats
`debug goto` and `debug warp` (--lab-verbs) are SETUP only. Skips without MPQs."""
import json, os, sys, time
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
def wt(s):
    text = s.cmd("debug warptriggers")
    assert text.rstrip().endswith("ok"), text
    return json.loads(text.splitlines()[0])
def level(s):
    return int(s.cmd("debug level").split()[1])
def expand(runs):
    return {(x, y) for y, x0, x1 in runs for x in range(x0, x1 + 1)}
def warps(s):
    rows = []
    for line in s.cmd("debug warps").splitlines():
        f = line.split("\t")
        if len(f) >= 8:
            rows.append((int(f[0]), int(f[3]), float(f[4]), float(f[5]), float(f[6]), float(f[7])))
    return rows
def cell(sx, sy):
    return "%.1f %.1f" % ((sx + 0.5) / 5, (sy + 0.5) / 5)

s = Session(["--lab-verbs"], name="Wt", cls=3, seed=5)
try:
    for lvl in (2, 8, 9):
        r = s.cmd(f"debug goto {lvl}")
        check(r.startswith("ok"), f"goto {lvl}: {r.strip()}")
        time.sleep(2.0)
        doc = wt(s)
        eng = warps(s)
        check(doc["level"] == lvl and doc["unit"] == "subtile", f"level {lvl}: names the level and the unit")
        diffs = []
        if len(doc["warps"]) != len(eng):
            diffs.append(("count", len(doc["warps"]), len(eng)))
        for w, e in zip(doc["warps"], eng):
            if w["index"] != e[0] or w["to"] != e[1] or w["unit"] != [int(e[2] * 5), int(e[3] * 5)]:
                diffs.append((w["index"], w["to"], w["unit"], e))
            if e[4] >= 0 and (int(e[4] * 5), int(e[5] * 5)) not in expand(w["click"]):
                diffs.append(("click cell of debug warps outside the click set", w["index"], e[4:]))
            check(len(w["click"]) > 0 and len(w["reach"]) > 0, f"level {lvl} warp {w['index']}: click {len(expand(w['click']))} cells, reach {len(expand(w['reach']))} cells, truncated {w['truncated']}")
        check(not diffs and len(eng) > 0, f"level {lvl}: {len(eng)} warps, 0 differences against `debug warps` ({diffs[:3]})")
        for w in doc["warps"]:
            click, reach = expand(w["click"]), expand(w["reach"])
            if not reach:
                continue
            # the hero stands on a free reach cell (`debug warp` moves it to the nearest free spot, which may be out of reach)
            free = [c for c in sorted(reach, key=lambda c: (abs(c[0] - w["unit"][0]) + abs(c[1] - w["unit"][1]), c))
                    if s.cmd("debug blocked " + cell(*c)).split()[1] == "0"]
            check(len(free) > 0, f"level {lvl} warp {w['index']}: a free cell within reach")
            if not free:
                continue
            stand = free[0]
            inside = sorted(click)
            pick_in = [inside[i * (len(inside) - 1) // 5] for i in range(6)] if len(inside) > 5 else inside
            edge = sorted({(x1 + 1, y) for y, x0, x1 in w["click"]} | {(x0 - 1, y) for y, x0, x1 in w["click"]})
            pick_out = [c for c in edge if c not in click]
            pick_out = [pick_out[i * (len(pick_out) - 1) // 5] for i in range(6)] if len(pick_out) > 5 else pick_out
            bad_in = bad_out = 0
            for tag, cells in (("in", pick_in), ("out", pick_out)):
                for c in cells:
                    s.cmd(f"debug goto {lvl}")
                    s.cmd("debug kill")   # SETUP: a monster's blow would interrupt the walk and make a taken warp look missed
                    time.sleep(0.6)
                    # a move to the hero's own position is the controller's stop, not a click on the warp: stand elsewhere then
                    s.cmd("debug warp " + cell(*(free[1] if c == stand and len(free) > 1 else stand)))
                    time.sleep(0.4)
                    s.cmd("cmd move " + cell(*c))
                    fired = False
                    for _ in range(12):   # a far cell: the hero walks to the tile unit first, then takes the warp
                        time.sleep(0.5)
                        fired = level(s) == w["to"]
                        if fired:
                            break
                    if tag == "in" and not fired:
                        bad_in += 1
                        print("  not taken: click cell", c, "from", stand, "unit", w["unit"], "players:", s.cmd("debug players").split("\n")[0][:80])
                    if tag == "out" and fired:
                        bad_out += 1
                        print("  taken: click cell", c, "from", stand)
            check(bad_in == 0 and bad_out == 0, f"level {lvl} warp {w['index']}: {len(pick_in)} listed cells take the warp, {len(pick_out)} cells beside the set do not ({bad_in} + {bad_out} differences)")
        s.cmd(f"debug goto {lvl}")
        time.sleep(1.0)
        before = (s.cmd("state"), s.cmd("debug warps"), s.cmd("debug presets"), wt(s))
        for _ in range(3):
            s.cmd("debug warptriggers")
        after = (s.cmd("state"), s.cmd("debug warps"), s.cmd("debug presets"), wt(s))
        check(before[1:] == after[1:], f"level {lvl}: warps, presets and warptriggers unchanged after reads")
finally:
    s.close()
s2 = Session([], name="Wt", cls=3, seed=5)   # no --lab-verbs: the verb is on the read-only allow-list
try:
    r = s2.cmd("debug warptriggers")
    check("lab verbs off" not in r, "debug warptriggers answers without --lab-verbs: " + r[:40].strip())
finally:
    s2.close()
sys.exit(1 if failures else 0)
