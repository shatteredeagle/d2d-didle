#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Differentials for the town-portal use-item verb, the fused cast verb and the hold verb (fork lab; bot repo design notes
input-i3.md section 3 and input-cast-verbs.md sections 2 and 3, ADR 0021 there). Two headless d2d in lockstep, same seed and
same setup; the verb on one, the engine's own client path on the other (a right-click through the pack, a hand chosen with
`cmd select` and a right-click on the field, a held mouse button); both advance the same number of world ticks and a state
digest is compared after each step. A non-refusal step must change the verb run (two idle runs cannot pass), a refusal
must move nothing. Usage: input_cast_tp_diff_d2d.py <path-to-d2d> [tp|cast|hold ...]. Skips without MPQs."""
import json, os, re, signal, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
parts_wanted = set(sys.argv[2:]) or {"tp", "cast", "hold"}
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)
signal.signal(signal.SIGTERM, lambda *_: sys.exit(3))   # a timeout still closes the d2d children (finally)

# d2d's --start-class order (charselect): 1 Necromancer, 2 Paladin, 3 Amazon, 4 Sorceress
NECRO, PALADIN, SORC = 1, 2, 4
SCREEN_W, VIEW_Y, ISO_W, ISO_H = 800, 600 // 2 - 8, 160, 80


class Session:
    def __init__(self, cls, extra=()):
        self.home = tempfile.mkdtemp(prefix="d2d_castdiff_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"))
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_castdiff_{os.getpid()}_{time.time_ns()}.sock")
        self.proc = subprocess.Popen([d2d, "--headless", "--no-save", "--seed", "3", "--data", data, "--devctl", self.sock,
                                      "--start-screen", "ingame", "--start-class", str(cls), "--start-name", "Cd", "--lab-verbs"] + list(extra),
                                     env=dict(os.environ, HOME=self.home), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(600):
            if os.path.exists(self.sock):
                break
            assert self.proc.poll() is None, "d2d exited during startup"
            time.sleep(0.1)
        for _ in range(300):
            if "screen=ingame" in self.cmd("state"):
                break
            time.sleep(0.2)
        time.sleep(0.5)
        assert self.cmd("lockstep on").startswith("lockstep=1")

    def cmd(self, line):
        with socket.socket(socket.AF_UNIX) as s:
            s.settimeout(60)
            s.connect(self.sock)
            s.sendall((line + "\n").encode())
            out = ""
            while not out.endswith("\n") or not out.rsplit("\n", 2)[-2].startswith(("ok", "err", "lockstep=")):
                chunk = s.recv(65536)
                assert chunk, f"{line!r}: closed after {out!r}"
                out += chunk.decode()
        return out

    def step(self, n=1, render=False):
        return self.cmd(f"step {n}" + (" render" if render else ""))

    def close(self):
        self.proc.terminate()
        self.proc.wait(10)

    def state(self):
        return dict(kv.split("=", 1) for kv in self.cmd("state").split() if "=" in kv)

    def items(self):
        return {int(m.group(5)): (m.group(1), int(m.group(2)), int(m.group(4)), int(m.group(6)), int(m.group(7)))
                for m in re.finditer(r"\[(\w+) loc=(\d+) slot=(\d+) q=\d+ panel=(\d+) id=(-?\d+) size=\d+x\d+ at=(\d+),(\d+)\]", self.cmd("items"))}

    def skillstate(self):
        return json.loads(self.cmd("debug skillstate").rsplit("ok\n", 1)[0])

    def monsters(self):
        rows = []
        for line in self.cmd("monsters").splitlines():
            f = line.split("\t")
            if len(f) >= 12:
                rows.append({"code": f[0], "x": float(f[1]), "y": float(f[2]), "sx": int(f[3]), "sy": int(f[4]), "hp": f[5], "mode": f[6], "id": int(f[11].lstrip("#"))})
        return rows

    def screen_of(self, x, y):
        st = self.state()
        cx, cy = (float(v) for v in st["cam"].split(","))
        dx, dy = x - cx, y - cy
        return SCREEN_W // 2 + round((dx - dy) * ISO_W / 2), VIEW_Y + round((dx + dy) * ISO_H / 2)


def json_dump(s, part):
    raw = s.cmd(f"dump {part}").rsplit("ok\n", 1)[0].strip()
    try:
        return json.loads(raw)
    except ValueError:
        return raw


def tp_digest(s):
    st = s.state()
    items = json_dump(s, "items")
    rows = [{k: r.get(k) for k in ("id", "code", "loc", "x", "y", "qty")} for r in items.get("items", [])] if isinstance(items, dict) else items
    portals = [line.split("\t")[1] for line in s.cmd("debug portals").splitlines() if "\t" in line]
    return {"items": rows, "held": st.get("held"), "portal_levels": portals, "portal_count": len(portals)}


def cast_digest(s):
    st, sk = s.state(), s.skillstate()
    missiles = []
    for line in s.cmd("debug missiles").splitlines():
        f = line.split()
        if len(f) >= 12:
            # unit id x y dx dy speed owner-type owner-unit ttl friendly name...: the name, the cell to half a cell, the owner
            missiles.append((" ".join(f[11:]), round(float(f[2]) * 2) / 2, round(float(f[3]) * 2) / 2, f[7], f[8]))
    return {"mana": st.get("mana"), "life": st.get("life"), "pmode": st.get("pmode"), "left": sk["left"], "right": sk["right"],
            "cooldowns": {r["id"]: r["cooldown"] for r in sk["skills"]}, "missiles": sorted(missiles),
            "monsters": sorted((m["id"], m["hp"], m["mode"], round(m["x"], 1), round(m["y"], 1)) for m in s.monsters()),
            "pets": st.get("pets"), "player": (st.get("cam"),)}


results = []


def cast_moved(skill):
    """A refused cast: the skill's delay did not restart, no new cast mode, no new pet, no new missile of that skill."""
    def moved(before, after):
        name_count = lambda d: sum(1 for m in d["missiles"] if m[3] == "0")   # owner type 0: the player's
        return (after["cooldowns"].get(skill, 0) > before["cooldowns"].get(skill, 0) or after["pets"] != before["pets"]
                or (after["pmode"] != before["pmode"] and after["pmode"] not in ("-", "NU", "TN", "DD", "DT")) or name_count(after) > name_count(before))
    return moved


def step(part, name, v, r, vact, ract, digest, ticks, noop=False, show=False):
    before = digest(v)
    reply = vact(v) or ""
    ract(r, reply)
    v.step(ticks); r.step(ticks)
    dv, dr = digest(v), digest(r)
    differs = sorted(k for k in dv if dv[k] != dr[k])
    if not noop and dv == before:
        differs.append("VERB-CHANGED-NOTHING")
    if noop and (noop(before, dv) if callable(noop) else dv != before):
        differs.append("REFUSAL-MOVED-SOMETHING")
    results.append((part, name, differs))
    if part == "cast" and "mana" in dv:
        print(f"     after: mana={dv['mana']} pmode={dv['pmode']} L={dv['left']} R={dv['right']} pets={dv['pets']} missiles={len(dv['missiles'])} "
              f"monsters={[m[1:3] for m in dv['monsters'] if m[2] not in ('DD',)]}")
    if part == "tp":
        tome = [row["qty"] for row in dv["items"] if row["code"] == "tbk"]
        print(f"     after: portals={dv['portal_count']} levels={dv['portal_levels']} scrolls={sum(1 for row in dv['items'] if row['code'] == 'tsc')} tome={tome} held={dv['held']}")
    head = reply.strip().splitlines()[0] if reply.strip() else ""
    print(f"{'OK  ' if not differs else 'DIFF'} {part:5} {name}: {head}" + (f"  differs: {differs}" if differs else ""), flush=True)
    if differs or show or os.environ.get("CD_SHOW"):
        for k in sorted(set(differs) & set(dv)):
            print(f"     verb {k}: {dv[k]}\n     ref  {k}: {dr[k]}")
    return dv, dr


def both(v, r, line):
    a, b = v.cmd(line), r.cmd(line)
    assert a.startswith("ok") == b.startswith("ok"), (line, a, b)
    return a


def both_step(v, r, n=1):
    v.step(n); r.step(n)


# ---- town portal: `cmd use` against the right-click on the pack cell ------------------------------------------------
CELL = 29
def rects(s):
    return json.loads(s.cmd("dump ui").rsplit("ok\n", 1)[0])["ui"]["rects"]


def rclick_pack(item):
    def f(s, _reply):
        if "inventory=1" not in s.cmd("state"):
            s.cmd("key i"); s.step(2, True)
        grid = rects(s)["inv_grid"]
        row = s.items()[item]
        s.cmd("rclick %d %d" % (grid[0] + row[3] * CELL + CELL // 2, grid[1] + row[4] * CELL + CELL // 2))
        s.step(2, True)
        s.cmd("key Escape"); s.step(2, True)
    return f


def pad_verb(n):
    """The pointer side spends 6 rendered frames on the panel; the verb side spends the same world ticks idle first."""
    def f(s, line):
        s.step(n, True)
        return s.cmd(line)
    return f


if "tp" in parts_wanted:
    v, r = Session(PALADIN), Session(PALADIN)
    try:
        for s in (v, r):
            s.cmd("debug goto 2"); s.step(10)
        ids = v.items()
        assert ids == r.items(), "the two runs start with different items"
        tsc = next(i for i, row in ids.items() if row[0] == "tsc")
        step("tp", "scroll in the Blood Moor (UseItem against right-click on the scroll)", v, r,
             lambda s: pad_verb(6)(s, f"cmd use {tsc}"), rclick_pack(tsc), tp_digest, 60)
        assert v.cmd("debug give tbk pack").startswith("ok") and r.cmd("debug give tbk pack").startswith("ok")
        both_step(v, r, 2)
        tbk = next(i for i, row in v.items().items() if row[0] == "tbk")
        assert next(i for i, row in r.items().items() if row[0] == "tbk") == tbk
        step("tp", "tome, first cast (charges 2 -> 1, the old pair closes)", v, r,
             lambda s: pad_verb(6)(s, f"cmd use {tbk}"), rclick_pack(tbk), tp_digest, 60)
        step("tp", "tome, second cast (charges 1 -> 0)", v, r,
             lambda s: pad_verb(6)(s, f"cmd use {tbk}"), rclick_pack(tbk), tp_digest, 60)
        step("tp", "refusal: empty tome", v, r,
             lambda s: pad_verb(6)(s, f"cmd use {tbk}"), rclick_pack(tbk), tp_digest, 60, noop=True)
        # an item on the cursor: a fresh scroll, the Identify scroll held
        assert v.cmd("debug give tsc pack").startswith("ok") and r.cmd("debug give tsc pack").startswith("ok")
        both_step(v, r, 2)
        tsc2 = next(i for i, row in v.items().items() if row[0] == "tsc")
        isc = next(i for i, row in v.items().items() if row[0] == "isc")
        both(v, r, f"cmd hand {isc}"); both_step(v, r, 3)
        step("tp", "refusal: an item on the cursor (UseItem only; the pointer would drop or swap it)", v, r,
             lambda s: pad_verb(6)(s, f"cmd use {tsc2}"), lambda s, rep: s.step(6, True), tp_digest, 60, noop=True)
        for s in (v, r):
            s.cmd("cmd grid 0 3"); s.step(3)
        assert v.state().get("held") in (None, "-1", "-", "0"), v.state().get("held")
        for s in (v, r):
            s.cmd("debug goto 1"); s.step(10)
        step("tp", "refusal: in town", v, r,
             lambda s: pad_verb(6)(s, f"cmd use {tsc2}"), rclick_pack(tsc2), tp_digest, 60, noop=True)
    finally:
        v.close(); r.close()


# ---- fused cast: `cmd skill id x y unit` against `cmd select` + a right-click; the select path puts the old hand back --
def setup_caster(s, skills):
    s.cmd("debug goto 2"); s.step(5)
    assert s.cmd("debug kill").startswith("ok")
    s.cmd("debug stat 12 30")    # level 30: the skills' required levels
    for sk in skills:
        got = s.cmd(f"debug points {sk} 1")
        assert got.startswith("ok"), (sk, got)
    s.cmd("debug stat 9 51200"); s.cmd("debug mana full"); s.step(2)


def select_click(skill, left, target):
    """The hand set by the picker's message, a hover, the press, then the old hand back (select again)."""
    def f(s, _reply):
        old = s.skillstate()["left" if left else "right"]
        s.cmd(f"cmd select {skill} {1 if left else 0}"); s.step(1, True)
        sx, sy = target(s)
        s.cmd(f"move {sx} {sy}"); s.step(1, True)
        s.cmd(f"{'click' if left else 'rclick'} {sx} {sy}"); s.step(1, True)
        s.cmd(f"cmd select {old} {1 if left else 0}")
    return f


def fused(skill, left, aim):
    def f(s):
        # The select path presses in the frame of its third step and that frame's tick takes the command; a devctl
        # command goes at the next tick: two idle steps, the verb, one step put both casts on the same tick.
        s.step(2, True)
        x, y, unit = aim(s)
        s.last_aim = (x, y)
        reply = s.cmd(f"cmd skill {skill} {x:.2f} {y:.2f} {unit} {1 if left else 0}")
        s.step(1, True)
        return reply
    return f


def at_monster(code):
    def aim(s):
        m = next(m for m in s.monsters() if m["code"] == code and m["mode"] not in ("DT", "DD"))
        return m["x"], m["y"], m["id"]
    def target(s):
        m = next(m for m in s.monsters() if m["code"] == code and m["mode"] not in ("DT", "DD"))
        return m["sx"], m["sy"]
    return aim, target


def at_cell(dx, dy):
    def aim(s):
        cx, cy = (float(v) for v in s.state()["cam"].split(","))
        return cx + dx, cy + dy, -1
    def target(s):
        return SCREEN_W // 2 + round((dx - dy) * ISO_W / 2), VIEW_Y + round((dx + dy) * ISO_H / 2)
    return aim, target


def lands(name, s, aim):
    centres = [m for m in cast_digest(s)["missiles"] if m[0] == "blizzardcenter"]
    ok = any(abs(m[1] - aim[0]) <= 1.0 and abs(m[2] - aim[1]) <= 1.0 for m in centres)
    results.append(("cast", name, [] if ok else ["NOT-ON-THE-CELL"]))
    print(f"{'OK  ' if ok else 'DIFF'} cast  {name}: aim={aim[0]:.1f},{aim[1]:.1f} centre={[(m[1], m[2]) for m in centres]}", flush=True)


if "cast" in parts_wanted:
    # Sorceress: a bolt at a unit, a point skill at a free cell and at a cell under a monster, refusals
    v, r = Session(SORC), Session(SORC)
    try:
        for s in (v, r):
            setup_caster(s, (36, 59))
        sk = v.skillstate()
        print(f"     setup: left={sk['left']} right={sk['right']} skills={[(x['id'], x['level'], x['mana']) for x in sk['skills']]}")
        for s in (v, r):
            assert s.cmd("debug spawn fallen1 1 near").startswith("ok"); s.step(2)
        aim, target = at_monster("fallen1")
        step("cast", "Fire Bolt at a Fallen (unit)", v, r, fused(36, False, aim), select_click(36, False, target), cast_digest, 30)
        aim, target = at_cell(3.5, 3.5)
        step("cast", "Blizzard at a free cell 5 cells away (point)", v, r, fused(59, False, aim), select_click(59, False, target), cast_digest, 30)
        lands("Blizzard at a free cell lands within one cell (verb run)", v, v.last_aim)
        lands("Blizzard at a free cell lands within one cell (select run)", r, v.last_aim)
        step("cast", "refusal: Blizzard on its own delay", v, r, fused(59, False, aim), select_click(59, False, target), cast_digest, 1, noop=cast_moved(59))
        both_step(v, r, 80)
        for s in (v, r):
            assert s.cmd("debug spawn fallen1 1 near").startswith("ok"); s.step(2)
        def under_monster(s):
            m = next(m for m in s.monsters() if m["code"] == "fallen1" and m["mode"] not in ("DT", "DD"))
            return m["x"], m["y"], -1
        def under_target(s):
            m = next(m for m in s.monsters() if m["code"] == "fallen1" and m["mode"] not in ("DT", "DD"))
            return m["sx"], m["sy"] + 30     # below the sprite's hover box: the ground there
        # No pointer twin: a press on that cell hovers the monster and names it. Both runs send the verb, and the
        # Blizzard's centre must land on the cell, not follow the unit.
        step("cast", "Blizzard at a cell with a monster, no unit given (both runs the verb; property)", v, r, fused(59, False, under_monster),
             lambda s, rep: fused(59, False, under_monster)(s), cast_digest, 30)
        lands("Blizzard at the monster's cell lands on the cell", v, v.last_aim)
        both_step(v, r, 80)
        for s in (v, r):
            s.cmd("debug stat 8 0"); s.step(1)
        aim, target = at_cell(3.0, 1.0)
        step("cast", "refusal: no mana", v, r, fused(36, False, aim), select_click(36, False, target), cast_digest, 1, noop=cast_moved(36))
        for s in (v, r):
            s.cmd("debug mana full"); s.cmd("debug hit 100000"); s.step(10)
        step("cast", "refusal: dead hero", v, r, fused(36, False, aim), select_click(36, False, target), cast_digest, 1, noop=cast_moved(36))
    finally:
        v.close(); r.close()
    # Paladin: the left hand (Smite at a unit, shift-click as the player's in-place swing)
    v, r = Session(PALADIN), Session(PALADIN)
    try:
        for s in (v, r):
            setup_caster(s, (97,))
            assert s.cmd("debug spawn fallen1 1 near").startswith("ok"); s.step(2)
        aim, target = at_monster("fallen1")
        step("cast", "Smite, left hand, at a Fallen", v, r, fused(97, True, aim), select_click(97, True, target), cast_digest, 30)
    finally:
        v.close(); r.close()
    # Necromancer: a corpse skill with the corpse's unit against the click on the corpse
    v, r = Session(NECRO), Session(NECRO)
    try:
        for s in (v, r):
            setup_caster(s, (70,))
            assert s.cmd("debug spawn fallen1 1 near").startswith("ok"); s.step(2)
            assert s.cmd("debug kill").startswith("ok"); s.step(40)
        def corpse(s):
            m = next(m for m in s.monsters() if m["code"] == "fallen1")
            return m["x"], m["y"], m["id"]
        def corpse_target(s):
            m = next(m for m in s.monsters() if m["code"] == "fallen1")
            return m["sx"], m["sy"]
        step("cast", "Raise Skeleton on a Fallen corpse", v, r, fused(70, False, corpse), select_click(70, False, corpse_target), cast_digest, 40)
        step("cast", "refusal: the corpse is used up", v, r, fused(70, False, corpse), select_click(70, False, corpse_target), cast_digest, 40, noop=cast_moved(70))
    finally:
        v.close(); r.close()


# ---- hold: `cmd skillhold` against a held mouse button --------------------------------------------------------------
# Only the LEFT button can be held from devctl: main.cpp drops mouse.rdown every frame unless SDL_GetMouseState shows the
# right button, and a pushed event does not set that state (V by source read and by this test: a pushed right press casts
# once, the hold never repeats). So the twin is a left-hand hold latched on a monster (hand_hold::Held::kLatched); the
# right-hand holds (a channel and a repeat) are checked on the verb run alone: more than one cast while held, none after.
def hold_digest(s):
    d = cast_digest(s)
    d.pop("left"); d.pop("right")    # both end with the held skill on the hand
    return d


if "hold" in parts_wanted:
    frames = 50
    v, r = Session(PALADIN), Session(PALADIN)
    try:
        for s in (v, r):
            setup_caster(s, (106,))    # Zeal: a repeat skill of the left hand
            assert s.cmd("debug spawn fallen1 1 near").startswith("ok"); s.step(2)
            m = next(m for m in s.monsters() if m["code"] == "fallen1")
            assert s.cmd(f"debug mon set {m['id']} maxlife 4000 life 4000").startswith("ok")
            s.step(1)
        def verb_hold(s):
            s.step(2, True)
            m = next(m for m in s.monsters() if m["code"] == "fallen1")
            reply = s.cmd(f"cmd skillhold 106 {m['x']:.2f} {m['y']:.2f} {m['id']} {frames} 1")
            s.step(frames - 1, True)
            return reply
        def mouse_hold(s, _reply):
            s.cmd("cmd select 106 1"); s.step(1, True)
            m = next(m for m in s.monsters() if m["code"] == "fallen1")
            s.cmd(f"move {m['sx']} {m['sy']}"); s.step(1, True)
            s.cmd(f"click {m['sx']} {m['sy']} down"); s.step(frames - 1, True)
            s.cmd(f"click {m['sx']} {m['sy']} up")
        step("hold", "Zeal held on a Fallen, left hand (skillhold against a held left button)", v, r, verb_hold, mouse_hold, hold_digest, 1)
        print(f"     verb status: {v.cmd('cmd skillhold status').splitlines()[0]}  mana {v.state()['mana']} / {r.state()['mana']}  "
              f"fallen {[m['hp'] for m in v.monsters() if m['code'] == 'fallen1']} / {[m['hp'] for m in r.monsters() if m['code'] == 'fallen1']}")
        v.step(30); r.step(30)
        a, b = hold_digest(v), hold_digest(r)
        late = sorted(k for k in a if a[k] != b[k])
        results.append(("hold", "Zeal after the release, 30 ticks on", late))
        print(f"{'OK  ' if not late else 'DIFF'} hold  Zeal after the release, 30 ticks on" + (f"  differs: {late}" if late else ""))
        for k in late:
            print(f"     verb {k}: {a[k]}\n     ref  {k}: {b[k]}")
    finally:
        v.close(); r.close()
    for skill, name in ((41, "Inferno (channel), right hand"), (36, "Fire Bolt (repeat), right hand")):
        v = Session(SORC)
        try:
            setup_caster(v, (skill,))
            mana0 = int(v.state()["mana"].split("/")[0])
            cx, cy = (float(x) for x in v.state()["cam"].split(","))
            reply = v.cmd(f"cmd skillhold {skill} {cx + 3:.2f} {cy + 1:.2f} -1 {frames} 0")
            seen = set()
            for _ in range(frames // 5):
                v.step(5)
                seen |= {(m[0], m[1], m[2]) for m in cast_digest(v)["missiles"]}
            v.step(2)
            status = v.cmd("cmd skillhold status").splitlines()[0]
            mana1 = int(v.state()["mana"].split("/")[0])
            v.step(100)
            quiet = cast_digest(v)["missiles"]
            mana2 = int(v.state()["mana"].split("/")[0])
            # held: missiles of more than one cast came while held (distinct cells over the hold); let go: done, none left
            # after 100 ticks and mana only regenerates
            ok = "state=done" in status and len(seen) > 2 and not quiet and mana2 >= mana1
            results.append(("hold", name + " (verb run only)", [] if ok else ["HOLD-PROPERTY"]))
            print(f"{'OK  ' if ok else 'DIFF'} hold  {name} (verb run only): {reply.strip()} -> {status}; mana {mana0} -> {mana1} at the release -> {mana2} 100 ticks after; "
                  f"missile sightings while held {len(seen)}, after {len(quiet)}")
        finally:
            v.close()

bad = [(p, n, d) for p, n, d in results if d]
print(f"steps: {len(results)}  differences: {len(bad)}")
for p, n, d in bad:
    print(f"  DIFF {p}: {n}: {d}")
sys.exit(1 if bad else 0)
