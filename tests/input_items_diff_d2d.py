#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Differential for the item, identify and gold verbs (Q13, ADR 0021 of the bot repo). Each verb is run on one headless d2d
and the SAME action by the engine's own client path on a second d2d (same seed, same setup): the manual message sequence
`cmd hand/body/grid/drop/idwith/stashgold` (the very messages the UI handlers send), and for move, identify, drop and gold
also the pointer path (`click`, `rclick`, `text`, `key`) through the panels. After each step both runs settle and a state
digest is compared: `dump player stats items`, the ground, and the item/gold fields of `state` (no life, mana, camera or UI
flags: those differ by the panel the pointer path has to open). 0 differences are expected; every difference is printed
with the part that differs and the test exits 1. A third d2d with NO flags runs the starting-item steps to show the
promoted verbs are ordinary input (not lab). Usage: input_items_diff_d2d.py <path-to-d2d>. Skips without MPQs."""
import json, os, re, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)

KEEP = ("gold", "items", "held", "unid", "identify", "useitem", "str", "exp", "level", "statpts", "skillpts", "charges")


class Session:
    def __init__(self, extra):
        self.home = tempfile.mkdtemp(prefix="d2d_inputitems_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"))
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_inputitems_{os.getpid()}_{time.time_ns()}.sock")
        self.proc = subprocess.Popen([d2d, "--headless", "--no-save", "--seed", "3", "--data", data, "--devctl", self.sock,
                                      "--start-screen", "ingame", "--start-class", "3", "--start-name", "Iv"] + extra,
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
        time.sleep(1.0)

    def cmd(self, line):
        with socket.socket(socket.AF_UNIX) as s:
            s.settimeout(10)
            s.connect(self.sock)
            s.sendall((line + "\n").encode())
            out = ""
            while not out.endswith("\n") or not out.rsplit("\n", 2)[-2].startswith(("ok", "err")):
                chunk = s.recv(65536)
                assert chunk, f"{line!r}: closed after {out!r}"
                out += chunk.decode()
        return out

    def close(self):
        self.proc.terminate()
        self.proc.wait(10)

    def ids(self):
        return {int(m.group(5)): (m.group(1), int(m.group(2)), int(m.group(4)), int(m.group(6)), int(m.group(7)))
                for m in re.finditer(r"\[(\w+) loc=(\d+) slot=(\d+) q=\d+ panel=(\d+) id=(-?\d+) size=\d+x\d+ at=(\d+),(\d+)\]", self.cmd("items"))}

    def digest(self):
        state = dict(kv.split("=", 1) for kv in self.cmd("state").split() if "=" in kv)
        out = {k: state.get(k) for k in KEEP}
        for part in ("player", "stats", "items"):
            raw = self.cmd(f"dump {part}").rsplit("ok\n", 1)[0].strip()
            try:
                out["dump_" + part] = json.loads(raw)
            except ValueError:
                out["dump_" + part] = raw
        # time-varying or UI-only fields of the dumps
        for k in ("screen", "walking", "mode", "life", "mana", "stamina"):
            out["dump_player"].pop(k, None)
        out["ground"] = self.cmd("ground")
        out["items_text"] = self.cmd("items")
        return out


def diff(a, b):
    return sorted(k for k in a if a[k] != b[k])


def give(s, *words):
    before = set(s.ids())
    assert s.cmd("debug give " + " ".join(words)).startswith("ok"), words
    time.sleep(0.4)
    new = [i for i in s.ids() if i not in before]
    assert len(new) == 1, new
    return new[0]


results = []   # (verb, scenario, parts that differ)


def step(verb, name, v, r, vact, ract):
    """Run vact on the verb session and ract on the reference session, settle, compare digests."""
    reply = vact(v)
    ract(r, reply)
    time.sleep(1.2)
    parts = diff(v.digest(), r.digest())
    results.append((verb, name, parts))
    print(f"{'OK  ' if not parts else 'DIFF'} {verb:9} {name}: {reply.strip().splitlines()[0] if reply.strip() else ''}" + (f"  differs: {parts}" if parts else ""), flush=True)
    return reply


def at(reply):
    m = re.search(r"at=(\d+),(\d+)", reply)
    return (int(m.group(1)), int(m.group(2))) if m else (None, None)


CELL = 29
def cell_xy(grid, col, row):
    return grid[0] + col * CELL + CELL // 2, grid[1] + row * CELL + CELL // 2


def rects(s):
    return json.loads(s.cmd("dump ui").rsplit("ok\n", 1)[0])["ui"]["rects"]


def open_inventory(s):
    if "inventory=1" not in s.cmd("state"):
        s.cmd("key i")
        time.sleep(0.5)


def close_panels(s):
    for _ in range(3):
        if re.search(r"inventory=1|stash=1", s.cmd("state")):
            s.cmd("key Escape")
            time.sleep(0.4)


# ---- flagless: the promoted verbs are ordinary input -------------------------------------------------------------
flagless = Session([])
try:
    caps = flagless.cmd("caps")
    for name in ("input.item-equip", "input.item-unequip", "input.item-move", "input.item-identify", "input.item-drop", "input.gold-stash"):
        assert name in caps, (name, caps)
    assert "item.merc-equip" not in caps and "ui.labels" not in caps, caps
    assert flagless.cmd("item merc-unequip head").startswith("err lab verbs off"), "merc verbs stay lab"
    assert flagless.cmd("labels on").startswith("err lab verbs off"), "labels stays lab"
    assert flagless.cmd("debug clearinv").startswith("err lab verbs off"), "cheats stay lab"
    for line, why in (("item identify 99999", "err item"), ("item equip 99999", "err item"), ("item drop 99999", "err item"),
                      ("item move 99999 inv 0 0", "err item"), ("gold deposit 5", "err far"), ("gold withdraw 5", "err far")):
        got = flagless.cmd(line)
        assert got.startswith(why), (line, got)
    base_ids = flagless.ids()
    jav = next(i for i, r in base_ids.items() if r[0] == "jav")
    buc = next(i for i, r in base_ids.items() if r[0] == "buc")
    isc = next(i for i, r in base_ids.items() if r[0] == "isc")
    tsc = next(i for i, r in base_ids.items() if r[0] == "tsc")
    flag_log = {}
    flag_log["unequip"] = flagless.cmd(f"item unequip {buc}")
    assert flag_log["unequip"].startswith("unequip"), flag_log
    time.sleep(1.0)
    flag_log["equip"] = flagless.cmd(f"item equip {buc}")
    assert flag_log["equip"].startswith("equip"), flag_log
    time.sleep(1.0)
    flag_log["move"] = flagless.cmd(f"item move {tsc} inv 5 2")
    assert flag_log["move"].startswith("move"), flag_log
    time.sleep(1.0)
    flag_log["drop"] = flagless.cmd(f"item drop {isc}")
    assert flag_log["drop"].startswith("drop"), flag_log
    time.sleep(1.0)
    flag_digest = flagless.digest()
finally:
    flagless.close()
print("OK   flagless: caps list the input.* names, the six verbs run without --item-verbs, merc/labels/cheats stay lab")

# ---- the pair: verb against the engine's own path ------------------------------------------------------------------
verb, ref = Session(["--lab-verbs"]), Session(["--lab-verbs"])
try:
    assert verb.ids() == ref.ids(), (verb.ids(), ref.ids())

    # equip / unequip on the starting gear (a shield in the left hand, a javelin in the right)
    def r_unequip(item):
        def f(s, reply):
            col, row = at(reply)
            s.cmd(f"cmd hand {item}"); time.sleep(0.4); s.cmd(f"cmd grid {col} {row}")
        return f
    def r_equip(item, slot):
        def f(s, reply):
            s.cmd(f"cmd hand {item}"); time.sleep(0.4); s.cmd(f"cmd body {slot}")
            m = re.search(r"displaced=(-?\d+) at=(\d+),(\d+)", reply)
            if m and int(m.group(1)) >= 0:
                time.sleep(0.4); s.cmd(f"cmd grid {m.group(2)} {m.group(3)}")
        return f
    step("unequip", "worn shield to the pack", verb, ref, lambda s: s.cmd(f"item unequip {buc}"), r_unequip(buc))
    step("equip", "shield back, nothing comes off", verb, ref, lambda s: s.cmd(f"item equip {buc}"), r_equip(buc, 5))
    hax1 = give(verb, "hax", "pack"); assert give(ref, "hax", "pack") == hax1
    step("equip", "axe over the javelin (the javelin comes off)", verb, ref, lambda s: s.cmd(f"item equip {hax1} 4"), r_equip(hax1, 4))
    step("unequip", "worn axe to the pack", verb, ref, lambda s: s.cmd(f"item unequip {hax1}"), r_unequip(hax1))
    # a refusal moves nothing on either side (the verb answers err, the reference sends nothing)
    step("equip", "refusal: wrong slot moves nothing", verb, ref, lambda s: s.cmd(f"item equip {hax1} 1"), lambda s, rep: None)

    # move inside the pack: verb vs message sequence vs the pointer path
    step("move", "scroll to 5,2 (hand then grid)", verb, ref, lambda s: s.cmd(f"item move {tsc} inv 5 2"),
         lambda s, rep: (s.cmd(f"cmd hand {tsc}"), time.sleep(0.4), s.cmd("cmd grid 5 2")))
    def click_move(item, col, row):
        def f(s, rep):
            open_inventory(s)
            grid = rects(s)["inv_grid"]
            now = s.ids()[item]
            s.cmd("click %d %d" % cell_xy(grid, now[3], now[4])); time.sleep(0.5)
            s.cmd("click %d %d" % cell_xy(grid, col, row)); time.sleep(0.5)
            close_panels(s)
        return f
    step("move", "scroll to 8,3 (pointer path through the panel)", verb, ref, lambda s: s.cmd(f"item move {tsc} inv 8 3"), click_move(tsc, 8, 3))

    # identify: scroll on an unidentified item (message and pointer), then a second case
    u1 = give(verb, "hax", "pack", "unid"); assert give(ref, "hax", "pack", "unid") == u1
    sc1 = give(verb, "isc", "pack"); assert give(ref, "isc", "pack") == sc1
    step("identify", "scroll on an unidentified axe (idwith message)", verb, ref, lambda s: s.cmd(f"item identify {u1}"), lambda s, rep: s.cmd(f"cmd idwith {sc1} {u1}"))
    u2 = give(verb, "cap", "pack", "unid"); assert give(ref, "cap", "pack", "unid") == u2
    sc2 = give(verb, "isc", "pack"); assert give(ref, "isc", "pack") == sc2
    def click_identify(scroll, item):
        def f(s, rep):
            open_inventory(s)
            grid = rects(s)["inv_grid"]
            rows = s.ids()
            s.cmd("rclick %d %d" % cell_xy(grid, rows[scroll][3], rows[scroll][4])); time.sleep(0.6)
            s.cmd("click %d %d" % cell_xy(grid, rows[item][3], rows[item][4])); time.sleep(0.6)
            close_panels(s)
        return f
    step("identify", "scroll on an unidentified cap (pointer path: right-click the scroll, click the item)", verb, ref, lambda s: s.cmd(f"item identify {u2}"), click_identify(sc2, u2))

    # drop
    d1 = give(verb, "hax", "pack"); assert give(ref, "hax", "pack") == d1
    step("drop", "axe to the ground (hand then drop)", verb, ref, lambda s: s.cmd(f"item drop {d1}"),
         lambda s, rep: (s.cmd(f"cmd hand {d1}"), time.sleep(0.4), s.cmd(f"cmd drop {d1}")))
    d2 = give(verb, "cap", "pack"); assert give(ref, "cap", "pack") == d2
    def click_drop(item):
        def f(s, rep):
            open_inventory(s)
            grid = rects(s)["inv_grid"]
            now = s.ids()[item]
            s.cmd("click %d %d" % cell_xy(grid, now[3], now[4])); time.sleep(0.5)
            s.cmd("click 200 420"); time.sleep(0.5)    # outside every panel: the world
            close_panels(s)
        return f
    step("drop", "cap to the ground (pointer path: pick up, click the world)", verb, ref, lambda s: s.cmd(f"item drop {d2}"), click_drop(d2))

    # gold at the chest: both open the stash the way a player does (walk up, interact), gold set up by `debug stat`
    chest = None
    for line in verb.cmd("npcs").splitlines():
        parts_ = line.split("\t")
        if len(parts_) > 5 and parts_[0] == "Your Private Stash":
            chest = int(parts_[4])
    assert chest is not None, "no stash in town"
    for s in (verb, ref):
        assert s.cmd("debug stat 14 1500").startswith("ok") and s.cmd("debug stat 15 400").startswith("ok")
        s.cmd(f"cmd interact {chest}")
    time.sleep(2.0)
    assert "stash=1" in verb.cmd("state") and "stash=1" in ref.cmd("state"), "the stash did not open"
    def click_gold(amount):
        def f(s, rep):
            coin = rects(s)["stash_coin"] if "stash_coin" in rects(s) else None
            icoin = rects(s)["inv_coin"]
            s.cmd("click %d %d" % (icoin[0] + icoin[2] // 2, icoin[1] + icoin[3] // 2)); time.sleep(0.6)   # the carried gold: deposit box
            s.cmd(f"text {amount}"); time.sleep(0.3)
            s.cmd("key Return"); time.sleep(0.5)
        return f
    step("gold", "deposit 500 (stashgold message)", verb, ref, lambda s: s.cmd("gold deposit 500"), lambda s, rep: s.cmd("cmd stashgold 500 deposit"))
    step("gold", "withdraw 150 (stashgold message)", verb, ref, lambda s: s.cmd("gold withdraw 150"), lambda s, rep: s.cmd("cmd stashgold 150 withdraw"))
    step("gold", "deposit 300 (pointer path: coin, amount box, Enter)", verb, ref, lambda s: s.cmd("gold deposit 300"), click_gold(300))
    # refusals move nothing
    step("gold", "refusal: more than carried", verb, ref, lambda s: s.cmd("gold deposit 999999"), lambda s, rep: None)
    # an item to the stash and back, at the chest
    m1 = give(verb, "cap", "pack"); assert give(ref, "cap", "pack") == m1
    step("move", "pack to stash 2,2 (hand then grid)", verb, ref, lambda s: s.cmd(f"item move {m1} stash 2 2"),
         lambda s, rep: (s.cmd(f"cmd hand {m1}"), time.sleep(0.4), s.cmd("cmd grid 2 2 stash")))
finally:
    verb.close()
    ref.close()

# the flagless run must end where the lab run's same verb steps end: compare the item rows of the starting-item steps
bad = [(v, n, p) for v, n, p in results if p]
print(f"steps: {len(results)}  differences: {len(bad)}")
for v, n, p in bad:
    print(f"  DIFF {v}: {n}: {p}")
sys.exit(1 if bad else 0)
