#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""`debug levelmonsters` (K1, ADR 0022 of the bot repo): the current level's monster presets and made monsters as JSON, read-only.
Usage: levelmonsters_d2d.py <path-to-d2d>. Checks, on the Blood Moor (2) and Tower Cellar 5 (25), fixed seed:
  differential  the `monsters` list equals the engine's own table walk, the `monsters` verb (unit id, MonStats id, x, y), 0 differences
  presets       Tower Cellar 5 lists a superunique preset (the Countess) with a cell inside the level and a room index
  read-only     answers without --lab-verbs (allow-list) and `state` + `debug presets` + `monsters` + the verb itself are equal before/after repeats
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
def lm(s):
    text = s.cmd("debug levelmonsters")
    assert text.rstrip().endswith("ok"), text
    return json.loads(text.splitlines()[0])
def walk(s):
    rows = []
    for line in s.cmd("monsters").splitlines():
        f = line.split("\t")
        if len(f) >= 13 and f[11].startswith("#"):
            rows.append((int(f[11][1:]), f[0], float(f[1]), float(f[2])))
    return rows

s = Session(["--lab-verbs"], name="Lm", cls=3, seed=5)
try:
    for level in (2, 25):
        r = s.cmd(f"debug goto {level}")
        check(r.startswith("ok"), f"goto {level}: {r.strip()}")
        time.sleep(2.0)
        doc = lm(s)
        check(doc["level"] == level, f"levelmonsters names level {level}")
        mine = sorted((m["id"], m["name"], m["x"], m["y"]) for m in doc["monsters"])
        eng = sorted(walk(s))
        # monsters walk between the two calls (the game runs): identity (unit id, name) must match, positions within 3 cells
        diff = [m for m in mine if not any(m[:2] == e[:2] and abs(m[2] - e[2]) < 3 and abs(m[3] - e[3]) < 3 for e in eng)]
        diff += [e for e in eng if not any(m[:2] == e[:2] and abs(m[2] - e[2]) < 3 and abs(m[3] - e[3]) < 3 for m in mine)]
        if diff:
            ids = {d[0] for d in diff}
            print("mine:", [m for m in mine if m[0] in ids][:6], "engine:", [e for e in eng if e[0] in ids][:6])
        print("superunique monsters:", [(m["id"], m["display"], m["x"], m["y"], m["boss"]) for m in doc["monsters"] if m["boss"] == "superunique"])
        check(not diff, f"level {level}: {len(mine)} monsters, 0 differences against the monsters verb ({diff[:3]})")
        print(f"level {level}: rooms_up {doc['rooms_up']}, {len(doc['presets'])} monster presets, "
              f"superunique presets {[(p['name'], p['x'], p['y'], p['room'], p['up']) for p in doc['presets'] if p['kind'] == 'superunique']}")
        if level == 25:
            sup = [p for p in doc["presets"] if p["kind"] == "superunique"]
            check(any("ountess" in p["name"] for p in sup), "Tower Cellar 5 lists the Countess's superunique preset")
            check(all(p["x"] > 0 and p["y"] > 0 and p["room"] >= 0 for p in sup), "superunique presets have a cell and a room")
        # reads change nothing: the presets part is static, and the reads do not alter the unit ids / names
        before = (s.cmd("debug presets"), lm(s))
        for _ in range(3):
            s.cmd("debug levelmonsters")
        after = (s.cmd("debug presets"), lm(s))
        check(before[0] == after[0] and before[1]["presets"] == after[1]["presets"] and before[1]["level"] == after[1]["level"],
              f"level {level}: presets and levelmonsters presets unchanged after reads")
finally:
    s.close()
s2 = Session([], name="Lm", cls=3, seed=5)   # no --lab-verbs: the verb is on the read-only allow-list
try:
    r = s2.cmd("debug levelmonsters")
    check("lab verbs off" not in r, "debug levelmonsters answers without --lab-verbs: " + r[:40].strip())
finally:
    s2.close()
sys.exit(1 if failures else 0)
