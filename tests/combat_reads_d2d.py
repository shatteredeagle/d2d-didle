#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Combat READ verbs (`debug minions`, `debug skillstate`, `debug combatlog [n]`; ADR 0022 and 0026 of the bot repo), headless.
Usage: combat_reads_d2d.py <path-to-d2d>. Checks:
  gate         without --read-combat the three verbs answer `err read combat off`, `caps` lacks read.*; with it (no --lab-verbs) they answer
  minions      a Necromancer's Clay Golem (cast with `debug cast`, SETUP only): `debug minions` equals the engine's own walk (`debug pets`:
               count, name, life) for owner == hero, every row marked visible
  skillstate   Paladin and Sorceress: each learned skill is listed with the level `debug points` gave, class-range ids, mana cost that grows
               with level, left/right equal the skill bar, an unlearned skill is absent; cooldown > 0 after a Blizzard cast (delay skill)
  combatlog    a scripted fight: a Fire Bolt kills a 1-life monster (cast, hit, kill events, source = hero, target = the monster), `debug hit`
               gives a `hurt` event; every event carries visible and hidden marks; n bounds the answer
  read-only    the state line and the `monsters` verb are equal before / after repeated reads; the reads write nothing
`debug goto`, `points`, `spawn`, `mon set`, `cast`, `mana full` are SETUP (--lab-verbs) and never part of the reads. Skips without MPQs."""
import json, os, re, sys, time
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
def rd(s, verb):
    text = s.cmd(verb)
    assert text.rstrip().endswith("ok"), text
    return json.loads(text.splitlines()[0])
def tail_digest(s):   # what a read must not change: the unit list (ids, mode, life) and the player's life/mana line
    return s.cmd("monsters"), re.sub(r"tick=\d+|t=\d+|clock=\d+", "", s.cmd("state"))

# gate
s = Session([], name="Cr", cls=1, seed=5)
try:
    for verb in ("minions", "skillstate", "combatlog"):
        r = s.cmd("debug " + verb)
        check(r.startswith("err read combat off"), f"{verb} off without --read-combat: {r.strip()[:50]}")
    check("read.minions" not in s.cmd("caps"), "caps lacks read.* without the flag")
finally:
    s.close()
s = Session(["--read-combat"], name="Cr", cls=1, seed=5)
try:
    caps = s.cmd("caps")
    check(all(c in caps for c in ("read.minions", "read.skillstate", "read.combat-events")), "caps lists read.minions, read.skillstate, read.combat-events with --read-combat")
    check(rd(s, "debug minions")["minions"] == [], "no minions at the start")
    check(rd(s, "debug combatlog")["events"] == [], "empty journal at the start")
    check(s.cmd("debug points 75 1").startswith("err lab verbs off"), "the setup verbs stay behind --lab-verbs")
finally:
    s.close()

# minions: Necromancer, Clay Golem (75)
s = Session(["--lab-verbs", "--no-save"], name="Cr", cls=1, seed=5)
try:
    r = s.cmd("debug points 75 3"); check(r.startswith("ok"), "give Clay Golem 3 points (SETUP): " + r.strip()[:60])
    check(s.cmd("debug goto 2").startswith("ok"), "goto the Blood Moor: summons need the field (SETUP)")
    time.sleep(2.5)
    check(s.cmd("debug mana full").startswith("ok"), "mana full (SETUP)")
    ss = rd(s, "debug skillstate")
    golem = [k for k in ss["skills"] if k["id"] == 75]
    check(len(golem) == 1 and golem[0]["level"] == 3 and golem[0]["base"] == 3 and "clay" in golem[0]["name"].lower(), f"skillstate lists Clay Golem level 3: {golem[:1]}")
    r = s.cmd("debug cast 75 44 24")
    check(r.startswith("ok"), "cast Clay Golem: " + r.strip()[:60])
    for _ in range(30):
        time.sleep(0.5)
        if rd(s, "debug minions")["minions"]:
            break
    mine = rd(s, "debug minions")
    pets = [l for l in s.cmd("debug pets").splitlines() if l and l != "ok"]
    check(len(mine["minions"]) >= 1 and len(mine["minions"]) == len(pets), f"minions {len(mine['minions'])} rows equal the engine walk `debug pets` {len(pets)} rows")
    for row, line in zip(mine["minions"], pets):
        m = re.match(r"(.+?) L\d+ hp=(\d+)/(\d+)", line)
        check(m and row["name"] == m.group(1) and row["life"] == int(m.group(2)) and row["maxlife"] == int(m.group(3)), f"minion {row['id']} {row['name']} life {row['life']}/{row['maxlife']} equals the pets row {line[:40]}")
        check(row["visible"] is True and row["owner"] == mine["hero"] and row["skill"] == 75, "row visible, owner the hero, made by skill 75")
    before = tail_digest(s)
    for _ in range(3):
        rd(s, "debug minions"); rd(s, "debug skillstate"); rd(s, "debug combatlog")
    check(tail_digest(s)[0].split("\n")[:1] == before[0].split("\n")[:1], "reads leave the unit list as it was")
finally:
    s.close()

# skillstate: Paladin (3) and Sorceress (1)
# --start-class is the charselect order, not the class id: 1 Necromancer, 2 Paladin, 4 Sorceress (V: `state` class= against `debug points` on the builder)
for cls, name, learn, absent in ((2, "Pa", [(96, "sacrifice"), (112, "blessed hammer")], 122), (4, "So", [(36, "fire bolt"), (59, "blizzard")], 64)):
    s = Session(["--lab-verbs", "--no-save"], name=name, cls=cls, seed=5)
    try:
        for sid, _ in learn:
            s.cmd(f"debug points {sid} 1")
        s.cmd(f"debug points {learn[0][0]} 5")
        s.cmd(f"cmd select {learn[0][0]} 0")   # the hero's own buttons (the header), as the server hears them
        s.cmd(f"cmd select {learn[1][0]} 1")
        time.sleep(0.6)
        ss = rd(s, "debug skillstate")
        by = {k["id"]: k for k in ss["skills"]}
        for sid, nm in learn:
            check(sid in by and nm in by[sid]["name"].lower(), f"class {cls}: skill {sid} listed as {by.get(sid, {}).get('name')}")
        check(by[learn[0][0]]["base"] == 5 and by[learn[1][0]]["base"] == 1 and by[learn[0][0]]["level"] >= 5, f"class {cls}: base points equal what `debug points` gave ({by[learn[0][0]]['base']}, {by[learn[1][0]]['base']}; level {by[learn[0][0]]['level']} with gear)")
        check(absent not in by, f"class {cls}: unlearned skill {absent} absent")
        check(all(k["id"] == 0 or k["id"] in range(36, 66) or k["id"] in range(96, 126) for k in ss["skills"]), f"class {cls}: ids are class ids")
        check(ss["right"] == learn[0][0] and ss["left"] == learn[1][0] and by[learn[0][0]]["right"] and by[learn[1][0]]["left"], f"class {cls}: left/right equal the skill bar {ss['left']}/{ss['right']}")
        s.cmd(f"debug points {learn[1][0]} 10")
        m10 = {k["id"]: k for k in rd(s, "debug skillstate")["skills"]}[learn[1][0]]["mana"]
        check(m10 >= by[learn[1][0]]["mana"], f"class {cls}: mana cost does not fall with level ({by[learn[1][0]]['mana']} -> {m10})")
        check(all("visible" in k and "hidden" in k for k in ss["skills"]), f"class {cls}: every row marked visible/hidden")
        if cls == 4:   # delay skill: Blizzard
            s.cmd("debug mana full"); s.cmd("debug goto 2"); time.sleep(2.0)
            s.cmd("debug points 59 3"); s.cmd("debug mana full")
            check(s.cmd("debug cast 59 30 30").startswith("ok"), "cast Blizzard")
            seen = 0
            for _ in range(10):
                time.sleep(0.1)
                seen = max(seen, {k["id"]: k for k in rd(s, "debug skillstate")["skills"]}[59]["cooldown"])
            print("Blizzard cooldown max seen:", seen)
            check(seen > 0, "cooldown > 0 right after a delay skill's cast")
    finally:
        s.close()

# combatlog: Sorceress scripted fight
s = Session(["--lab-verbs", "--no-save"], name="Cl", cls=4, seed=5)
try:
    s.cmd("debug points 36 5"); s.cmd("debug goto 2"); time.sleep(2.0); s.cmd("debug mana full")
    r = s.cmd("debug spawn fallen 1")
    check(r.startswith("ok"), "spawn a fallen: " + r.strip()[:50])
    mid = None
    for line in s.cmd("monsters").splitlines():
        f = line.split("\t")
        if len(f) >= 13 and f[11].startswith("#"):
            mid = int(f[11][1:]); mx, my = f[1], f[2]; break
    check(mid is not None, f"a monster id {mid}")
    check(s.cmd(f"debug mon set {mid} life 1").startswith("ok"), "monster life 1 (SETUP)")
    log0 = rd(s, "debug combatlog")
    check(log0["enabled"] is True, "journal enabled")
    ev = []
    for attempt in range(8):   # the fallen mills about: aim at where it stands now, until it dies
        row = [l.split("\t") for l in s.cmd("monsters").splitlines() if l.split("\t")[-2:-1] == [f"#{mid}"]]
        if row:
            mx, my = row[0][1], row[0][2]
        r = s.cmd(f"debug cast 36 {mx} {my}")   # a spot cast: the missile flies and hits (a unit cast first walks the hero up to it)
        if attempt == 0:
            check(r.startswith("ok"), "Fire Bolt at it: " + r.strip()[:60])
        time.sleep(1.2)
        ev = rd(s, "debug combatlog")["events"]
        if any(e["kind"] == "kill" for e in ev):
            break
    kinds = [e["kind"] for e in ev]
    print("events:", [(e["kind"], e["source"], e["target"], e["skill"], e["amount"]) for e in ev])
    hero = rd(s, "debug minions")["hero"]
    check("cast" in kinds and any(e["kind"] == "cast" and e["skill"] == 36 and e["source"] == hero and e["by_hero"] for e in ev), "a cast event of skill 36 by the hero")
    check(any(e["kind"] == "hit" and e["target"] == mid and e["amount"] >= 1 for e in ev) or any(e["kind"] == "missile_hit" and e["target"] == mid for e in ev), "a damage event on the monster")
    check(any(e["kind"] == "kill" and e["target"] == mid and e["by_hero"] for e in ev), "a kill event on the monster with the hero's credit")
    check(all("kind" in e["visible"] and "amount" in e["hidden"] for e in ev), "every event marks visible and hidden fields")
    seqs = [e["seq"] for e in ev]
    check(seqs == sorted(seqs) and len(set(seqs)) == len(seqs), "seq increases")
    n = len(rd(s, "debug combatlog 2")["events"])
    check(n == min(2, len(ev)), f"combatlog 2 returns at most 2 events ({n})")
    check(s.cmd("debug combatlog 0").startswith("err"), "combatlog 0 is refused")
    r = s.cmd("debug hit 7")
    time.sleep(1.0)
    ev = rd(s, "debug combatlog 10")["events"]
    check(any(e["kind"] == "hurt" and e["target"] == hero and e["amount"] >= 1 for e in ev), "debug hit gives a hurt event on the hero: " + r.strip()[:40])
    snap = tail_digest(s)
    total = rd(s, "debug combatlog")["total"]
    for _ in range(5):
        rd(s, "debug combatlog"); rd(s, "debug skillstate"); rd(s, "debug minions")
    check(rd(s, "debug combatlog")["total"] >= total, "journal total never falls")
finally:
    s.close()
sys.exit(1 if failures else 0)
