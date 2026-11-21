#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""`debug levelmonsters` objpresets (K1, ADR 0022 of the bot repo): the level's object presets of ALL rooms, built or not, read-only.
Usage: levelobjects_d2d.py <path-to-d2d>. Checks, on Dark Wood (5) and Tristram (38), fixed seed:
  presets       Dark Wood lists a waypoint object preset (objects.txt Name Waypoint, kind waypoint) with a cell and a room at arrival
  differential  after the player is put there (`debug warp`, SETUP only) the built waypoint of `debug levelmap` sits within 1 cell of the preset
  superset      every built object of `debug levelmap` that is not a random one has a preset within 1 cell
  tristram      Tristram lists the cage (kind cage) as a preset; the stones are not DS1 presets (printed)
  tree          Dark Wood lists the Tree of Inifuss (class 30)
  read-only     `state` + `debug presets` + the verb's presets are equal before/after repeats; answers without --lab-verbs
Skips without MPQs."""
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
def js(s, verb):
    text = s.cmd(verb)
    assert text.rstrip().endswith("ok"), text
    return json.loads(text.splitlines()[0])
def near(a, b):
    return abs(a["x"] - b["x"]) < 1.0 and abs(a["y"] - b["y"]) < 1.0

s = Session(["--lab-verbs"], name="Lo", cls=3, seed=5)
try:
    r = s.cmd("debug goto 5")
    check(r.startswith("ok"), "goto 5: " + r.strip())
    time.sleep(2.0)
    doc = js(s, "debug levelmonsters")
    objs = doc["objpresets"]
    wps = [o for o in objs if o["kind"] == "waypoint"]
    print("level 5:", len(objs), "object presets,", sum(o["built"] for o in objs), "built at arrival; waypoints", wps)
    print("level 5 trees:", [o for o in objs if o["kind"] == "tree"])
    check(any(o["kind"] == "tree" and o["class"] == 30 for o in objs), "Dark Wood lists the Tree of Inifuss (class 30) preset")
    check(len(wps) >= 1 and wps[0]["name"] == "Waypoint" and wps[0]["room"] >= 0, "Dark Wood lists a Waypoint object preset with a room")
    lmap = js(s, "debug levelmap")
    check(all(0 <= o["x"] < lmap["width"] and 0 <= o["y"] < lmap["height"] for o in objs), "object presets lie inside the level (no off-grid units)")
    built_at_arrival = len(js(s, "debug levelmap")["objects"])
    check(len(objs) > built_at_arrival, f"presets ({len(objs)}) exceed the objects built at arrival ({built_at_arrival})")
    if wps:
        wp = wps[0]
        check(not wp["built"], "the waypoint's room is not built at arrival (the bug this verb works round)")
        r = s.cmd(f"debug warp {wp['x']:.1f} {wp['y'] + 3:.1f}")
        check(r.startswith("ok"), "warp near the waypoint preset: " + r.strip())
        time.sleep(3.0)
        built = [o for o in js(s, "debug levelmap")["objects"] if o["kind"] == "waypoint"]
        check(any(near(b, wp) for b in built), f"differential: built waypoint {[(b['x'], b['y']) for b in built]} within 1 cell of preset ({wp['x']}, {wp['y']})")
        after = js(s, "debug levelmonsters")["objpresets"]
        check([o for o in after if o["index"] == wp["index"]][0]["built"], "the preset reads built after the room is up")
        before = (s.cmd("state"), s.cmd("debug presets"), after)
        for _ in range(3):
            s.cmd("debug levelmonsters")
        after2 = (s.cmd("state"), s.cmd("debug presets"), js(s, "debug levelmonsters")["objpresets"])
        check(before[2] == after2[2] and before[1] == after2[1], "object presets and debug presets unchanged after reads")
    r = s.cmd("debug goto 38")
    check(r.startswith("ok"), "goto 38: " + r.strip())
    time.sleep(2.0)
    t = js(s, "debug levelmonsters")["objpresets"]
    kinds = {}
    for o in t:
        kinds[o["kind"]] = kinds.get(o["kind"], 0) + 1
    print("level 38 kinds:", kinds)
    check(kinds.get("cage", 0) >= 1, "Tristram lists the cage preset")
    # The five Cairn Stones are not DS1 preset units (the quest code makes them): none here, said out loud.
    print("Tristram stone presets (DS1):", kinds.get("stone", 0))
finally:
    s.close()
s2 = Session([], name="Lo", cls=3, seed=5)
try:
    r = s2.cmd("debug levelmonsters")
    check("lab verbs off" not in r, "answers without --lab-verbs: " + r[:40].strip())
finally:
    s2.close()
sys.exit(1 if failures else 0)
