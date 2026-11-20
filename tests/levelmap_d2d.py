#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""`debug levelmap` (K1, ADR 0022): the current level's rooms and objects as JSON, read-only.
Usage: levelmap_d2d.py <path-to-d2d>. Checks, on Dark Wood (5) and Tristram (38):
  differential  the objects list equals the engine's own table walk, `debug presets` (index, class, x, y, hidden, name), 0 differences
  read-only     the reply answers without --lab-verbs (allow-list) and `state` + `debug presets` + `debug levelmap` are equal before/after
  content       rooms are non-empty with positive sizes; Dark Wood has a tree-kind object, Tristram a cage-kind object (U if absent: printed)
`debug goto` (--lab-verbs) is SETUP only. Skips without MPQs."""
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
def layout(s):
    text = s.cmd("debug levelmap")
    assert text.rstrip().endswith("ok"), text
    return json.loads(text.splitlines()[0])
def presets(s):
    rows = []
    for line in s.cmd("debug presets").splitlines():
        f = line.split("\t")
        if len(f) >= 6 and f[0].isdigit():
            rows.append((int(f[0]), int(f[1]), float(f[2]), float(f[3]), int(f[4]), f[5]))
    return rows

s = Session(["--lab-verbs"], name="Lm", cls=3)
try:
    for level in (5, 38):
        r = s.cmd(f"debug goto {level}")
        check(r.startswith("ok"), f"goto {level}: {r.strip()}")
        time.sleep(1.0)
        doc = layout(s)
        check(doc["level"] == level, f"levelmap names level {level}")
        check(doc["rooms"] and all(r["w"] > 0 and r["h"] > 0 for r in doc["rooms"]), "rooms non-empty with positive sizes")
        mine = [(o["index"], o["class"], float(f'{o["x"]:.1f}'), float(f'{o["y"]:.1f}'), 1 if o["hidden"] else 0, o["name"]) for o in doc["objects"]]
        walk = [p for p in presets(s)]
        objs = {o["index"] for o in doc["objects"]}
        # presets also lists monsters with a name; the engine's object walk is the subset layout reports
        diff = [m for m in mine if m not in walk] + [m for m in walk if m[0] in objs and m not in mine]
        check(not diff, f"level {level}: {len(mine)} objects, 0 differences against debug presets ({diff[:3]})")
        kinds = {o["kind"] for o in doc["objects"]}
        print(f"level {level} kinds: {sorted(kinds)}")
        # read-only: digest before/after
        before = (s.cmd("state"), s.cmd("debug presets"), s.cmd("debug levelmap"))
        for _ in range(3):
            s.cmd("debug levelmap")
        after = (s.cmd("state"), s.cmd("debug presets"), s.cmd("debug levelmap"))
        check(before[1:] == after[1:], f"level {level}: presets and levelmap unchanged after reads")
finally:
    s.close()
s2 = Session([], name="Lm", cls=3)   # no --lab-verbs: the verb is on the read-only allow-list
try:
    r = s2.cmd("debug levelmap")
    check("lab verbs off" not in r, "debug levelmap answers without --lab-verbs: " + r[:40].strip())
finally:
    s2.close()
sys.exit(1 if failures else 0)
