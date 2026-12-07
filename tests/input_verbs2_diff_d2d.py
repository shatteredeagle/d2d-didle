#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Differential for the second set of input verbs (Q13, ADR 0021 of the bot repo): buy, sell, waypoint, portal, pickup.
Each scenario runs the verb on one headless d2d and the SAME action by the engine's own client path on a second d2d (same
seed, same setup): the pointer path where the panels allow it (right-click a stock cell, ctrl-click a pack item, click the
ground item) and the manual message (`cmd waypoint`, `cmd interact -2000-k`). After each step both settle and a state digest
is compared (gold, items, held, the player dump, the ground, the vendor's stock): 0 differences are expected. Refusal steps
must change NOTHING on the verb side and name their cause. The verbs need no flag (ordinary input): a third d2d without
--lab-verbs checks `caps` and the refusals that need no setup. Usage: input_verbs2_diff_d2d.py <path-to-d2d>."""
import json, os, re, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)

KEEP = ("gold", "items", "held", "unid", "str", "exp", "level", "statpts", "skillpts", "charges")


class Session:
    def __init__(self, extra, cls=3):
        self.home = tempfile.mkdtemp(prefix="d2d_inputv2_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"))
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_inputv2_{os.getpid()}_{time.time_ns()}.sock")
        self.proc = subprocess.Popen([d2d, "--headless", "--no-save", "--seed", "3", "--data", data, "--devctl", self.sock,
                                      "--start-screen", "ingame", "--start-class", str(cls), "--start-name", "Iv"] + extra,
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

    def state(self):
        return dict(kv.split("=", 1) for kv in self.cmd("state").split() if "=" in kv)

    def dump(self, part):
        raw = self.cmd(f"dump {part}").rsplit("ok\n", 1)[0].strip()
        try:
            return json.loads(raw)
        except ValueError:
            return raw

    def ids(self):
        return {int(m.group(5)): (m.group(1), int(m.group(2)), int(m.group(4)), int(m.group(6)), int(m.group(7)))
                for m in re.finditer(r"\[(\w+) loc=(\d+) slot=(\d+) q=\d+ panel=(\d+) id=(-?\d+) size=\d+x\d+ at=(\d+),(\d+)\]", self.cmd("items"))}

    def digest(self):
        state = self.state()
        out = {k: state.get(k) for k in KEEP}
        for part in ("player", "stats", "items"):
            out["dump_" + part] = self.dump(part)
        # Time-varying: life, mana and stamina drift with regeneration and with a field monster's blow, and a blow wears
        # armour (durability); where the hero stands is compared per step (nopos).
        player = out["dump_player"].get("player", {}) if isinstance(out["dump_player"], dict) else {}
        for k in ("screen", "walking", "mode", "life", "mana", "stamina", "dir", "frame"):
            player.pop(k, None)
        stats = out["dump_stats"].get("stats", {}) if isinstance(out["dump_stats"], dict) else {}
        for i in (6, 8, 10):
            if i < len(stats.get("raw", [])):
                stats["raw"][i] = 0
        for row in (out["dump_items"].get("items", []) if isinstance(out["dump_items"], dict) else []):
            for k in ("inv_tint", "inv_colour", "inv_pic", "dur"):
                row.pop(k, None)
        # the ground as ids and codes (its screen columns follow the camera, which the pointer path moves a little)
        out["ground"] = sorted((l.split("\t")[0], l.split("\t")[4]) for l in self.cmd("ground").splitlines() if "\t" in l)
        out["items_text"] = "\n".join(l for l in self.cmd("items").splitlines() if not l.strip().startswith("Durability"))
        v = self.dump("vendor")
        out["vendor_stock"] = [[(i.get("code"), i.get("qty")) for i in tab] for tab in v["vendor"]["tabs"]] if isinstance(v, dict) and "vendor" in v else None
        out["level"] = self.cmd("debug level").strip()
        return out


def jdiff(a, b, path=""):
    """Field-level differences of two JSON-like values (IID_SHOW)."""
    if isinstance(a, dict) and isinstance(b, dict):
        return [d for k in sorted(set(a) | set(b)) for d in jdiff(a.get(k), b.get(k), f"{path}/{k}")]
    if isinstance(a, list) and isinstance(b, list) and len(a) == len(b):
        return [d for i, (x, y) in enumerate(zip(a, b)) for d in jdiff(x, y, f"{path}[{i}]")]
    return [] if a == b else [f"{path}: verb={a!r} ref={b!r}"]


def diff(a, b):
    return sorted(k for k in a if a[k] != b[k])


def until(fn, secs):
    end = time.time() + secs
    while time.time() < end:
        got = fn()
        if got:
            return got
        time.sleep(0.2)
    return None


results = []   # (verb, scenario, parts that differ)


def step(verb, name, v, r, vact, ract, noop=False, wait=1.5, expect=None, nopos=False):
    """Run vact on the verb session and ract on the reference, settle, compare digests. A step that is not a refusal must
    change the verb session (else two idle runs would pass); a refusal must change nothing and start with `expect`."""
    before = v.digest()
    reply = vact(v)
    ract(r, reply)
    time.sleep(wait)
    dv, dr = v.digest(), r.digest()
    if nopos:                  # a vendor step: where the hero stands is not the question (the pointer path may nudge it)
        for d in (dv, dr, before):
            d.pop("level", None)
            if isinstance(d.get("dump_player"), dict):
                d["dump_player"].get("player", {}).pop("x", None); d["dump_player"].get("player", {}).pop("y", None)
    parts = diff(dv, dr)
    if os.environ.get("IID_SHOW") and parts:
        for k in parts:
            print("  ", k, "; ".join(jdiff(dv[k], dr[k]))[:600])
    if not noop and dv == before:
        parts = parts + ["VERB-CHANGED-NOTHING"]
    if noop and dv != before:
        parts = parts + ["REFUSAL-MOVED-SOMETHING"]
    if expect and not reply.startswith(expect):
        parts = parts + [f"REPLY-NOT-{expect}"]
    results.append((verb, name, parts))
    print(f"{'OK  ' if not parts else 'DIFF'} {verb:9} {name}: {reply.strip().splitlines()[0] if reply.strip() else ''}" + (f"  differs: {parts}" if parts else ""), flush=True)
    return reply


def jline(reply):
    return json.loads(reply.splitlines()[0])


def give(s, *words):
    before = set(s.ids())
    assert s.cmd("debug give " + " ".join(words)).startswith("ok"), words
    time.sleep(0.4)
    new = [i for i in s.ids() if i not in before]
    assert len(new) == 1, new
    return new[0]


def npcs(s):
    return [l.split("\t") for l in s.cmd("npcs").splitlines() if "\t" in l]


def warp_near(s, row):
    s.cmd(f"debug warp {float(row[5]) + 1.2:.2f} {float(row[6]) + 0.2:.2f}")
    time.sleep(0.6)


def open_vendor(s, name):
    row = next(n for n in npcs(s) if n[0].lower().startswith(name) and n[3] == "1")
    warp_near(s, row)
    for _ in range(3):
        s.cmd(f"cmd interact {row[4]}")
        if until(lambda: "\t" in s.cmd("menu"), 30):
            break
    lines = [l.split("\t")[0] for l in s.cmd("menu").splitlines() if "\t" in l]
    trade = next((l for l in lines if "trade" in l.lower()), None)
    assert trade, f"{name}: no trade line in {lines}"
    assert s.cmd(f"menu choose {trade}").startswith("ok")
    assert until(lambda: s.state().get("store", "-1") != "-1", 15), f"{name}: the store did not open"
    time.sleep(0.5)


def stock_cell(s, code, nth=0):
    """(tab, index, col, row) of the nth stock entry with `code`."""
    hits = []
    for t, tab in enumerate(s.dump("vendor")["vendor"]["tabs"]):
        for i, it in enumerate(tab):
            if it["code"] == code:
                hits.append((t, i, it["x"], it["y"]))
    return hits[nth]


def rects(s):
    return json.loads(s.cmd("dump ui").rsplit("ok\n", 1)[0])["ui"]["rects"]


def ptr(s, verb, x, y, mods=""):
    """A pointer action as a player makes it: the pointer arrives first (d2d ignores a click without a hover), then the click."""
    s.cmd(f"move {x} {y}"); time.sleep(0.4)
    s.cmd(f"{verb} {x} {y} {mods}".rstrip()); time.sleep(0.6)


def click_buy(tab, col, row):
    def f(s, rep):
        rc = rects(s)
        tx, ty, tw, th = rc["store_tabs"][tab]
        for _ in range(4):        # the first click after a menu choice is eaten (V: dbg, 2 clicks needed): until the tab shows
            if re.search(rf"store_tab={tab}\b", s.cmd("state")):
                break
            ptr(s, "click", tx + tw // 2, ty + th // 2)
        sx, sy = rc["store_stock"][0], rc["store_stock"][1]
        gold0 = s.state().get("gold")
        for _ in range(3):        # a purchase shows in the gold; click again only while nothing happened
            ptr(s, "rclick", sx + col * 29 + 14, sy + row * 29 + 14)
            if s.state().get("gold") != gold0:
                break
    return f


def click_sell(item):
    def f(s, rep):
        rows = s.ids()
        grid = rects(s)["inv_grid"]
        gold0 = s.state().get("gold")
        for _ in range(3):
            ptr(s, "click", grid[0] + rows[item][3] * 29 + 14, grid[1] + rows[item][4] * 29 + 14, "ctrl")
            if s.state().get("gold") != gold0:
                break
    return f


def open_waypoint(s):
    row = next(n for n in npcs(s) if n[0] == "Waypoint")
    warp_near(s, row)
    for _ in range(4):
        s.cmd(f"cmd interact {row[4]}")
        if until(lambda: s.state().get("waypoint", "0") != "0", 20):
            return int(row[4])
    raise AssertionError("the waypoint panel did not open")


def close_panels(s):
    for _ in range(3):
        if re.search(r"inventory=1|stash=1|waypoint=[1-9]|store=[0-9]", s.cmd("state")):
            s.cmd("key Escape")
            time.sleep(0.4)


def ground_of(s, code):
    for line in reversed(s.cmd("ground").splitlines()):
        f = line.split("\t")
        if len(f) > 5 and f[0] == code:
            return int(f[4].lstrip("#")), int(f[2]), int(f[3])
    raise AssertionError(f"no {code} on the ground: {s.cmd('ground')}")


# ---- flagless: ordinary input -----------------------------------------------------------------------------------
flagless = Session([])
try:
    caps = flagless.cmd("caps")
    for name in ("input.buy", "input.sell", "input.waypoint", "input.portal", "input.pickup"):
        assert name in caps, (name, caps)
    for line, why in (("buy 0", "err closed"), ("sell 99999", "err closed"), ("waypoint 3", "err closed"), ("portal 0", "err none"),
                      ("pickup 99999", "err item"), ("buy", "err usage")):
        got = flagless.cmd(line)
        assert got.startswith(why), (line, got)
    assert jline(flagless.cmd("portal"))["portals"] == [], "a fresh game has no town portal"
finally:
    flagless.close()
print("OK   flagless: caps list the five names; the no-setup refusals name their cause")

verb, ref = Session(["--lab-verbs"]), Session(["--lab-verbs"])
try:
    for s in (verb, ref):
        s.cmd("debug stat 14 50000")
        s.cmd("debug wp all")
    assert verb.ids() == ref.ids()

    # ---- buy: Akara (potions, scrolls) -----------------------------------------------------------------------------
    open_vendor(verb, "akara"); open_vendor(ref, "akara")
    assert verb.dump("vendor") == ref.dump("vendor"), "the two stores differ before any step"
    for code, label in (("hp1", "a potion"), ("isc", "a scroll stack")):
        try:
            tab, idx, col, row = stock_cell(verb, code)
        except IndexError:
            print(f"SKIPPED buy {label}: Akara stocks no {code}")
            continue
        step("buy", f"{label} ({code}) from Akara: verb vs right-click on the stock cell", verb, ref,
             lambda s: s.cmd(f"buy {idx} {tab}"), click_buy(tab, col, row), expect="{", nopos=True)
    tab, idx, col, row = stock_cell(verb, "mp1")
    step("buy", "a second potion type (mp1)", verb, ref, lambda s: s.cmd(f"buy {idx} {tab}"), click_buy(tab, col, row), expect="{", nopos=True)
    # refusals: nothing changes on the verb side
    step("buy", "refusal: no such stock index", verb, ref, lambda s: s.cmd("buy 999 0"), lambda s, rep: None, noop=True, expect="err stock", nopos=True)
    for s in (verb, ref):
        s.cmd("debug stat 14 0"); s.cmd("debug stat 15 0")
    step("buy", "refusal: out of gold", verb, ref, lambda s: s.cmd(f"buy {idx} {tab}"), lambda s, rep: None, noop=True, expect="err gold", nopos=True)
    for s in (verb, ref):
        s.cmd("debug stat 14 50000")

    # ---- sell: Charsi ----------------------------------------------------------------------------------------------
    open_vendor(verb, "charsi"); open_vendor(ref, "charsi")
    rows = verb.ids()
    sellable = [i for i, r in rows.items() if r[0] in ("buc", "jav", "tsc", "isc") and r[1] == 0]   # stored in the pack
    pick = next((i for i, r in rows.items() if r[0] == "isc"), None)
    h1 = give(verb, "hax", "pack"); assert give(ref, "hax", "pack") == h1
    step("sell", "an axe from the pack: verb vs ctrl-click", verb, ref, lambda s: s.cmd(f"sell {h1}"), click_sell(h1), expect="{", nopos=True)
    c1 = give(verb, "cap", "pack"); assert give(ref, "cap", "pack") == c1
    step("sell", "a cap from the pack: verb vs the Sell message", verb, ref, lambda s: s.cmd(f"sell {c1}"), lambda s, rep: s.cmd(f"cmd sell {c1}"), expect="{", nopos=True)
    step("sell", "refusal: no such item", verb, ref, lambda s: s.cmd("sell 99999"), lambda s, rep: None, noop=True, expect="err item", nopos=True)
    close_panels(verb); close_panels(ref)
    step("sell", "refusal: no window open", verb, ref, lambda s: s.cmd(f"sell {pick}") if pick else "err closed\n", lambda s, rep: None, noop=True, expect="err closed", nopos=True)

    # ---- pickup: an item and a gold pile (in town: no monster keeps the hero busy) ---------------------------------------------------------------------------
    # Before any field visit: `debug give` rolls on the game seed, and in the field a monster's server missiles draw it too
    # (a Fallen Shaman by the Cold Plains waypoint fires about every 1.3 s), so after one the two sessions' seeds differ by
    # how long each stood there, a wall-clock difference, and the axe (ethereal) and gold rolls with them. In town both
    # seeds are still the same.
    # Away from Charsi first: the sales over the purse cap left their gold at his feet, and the click path's walk would take it.
    for s in (verb, ref):
        warp_near(s, next(n for n in npcs(s) if n[0] == "Waypoint"))
    for s in (verb, ref):
        s.cmd("debug give hax"); time.sleep(0.6)
    gv, gr = ground_of(verb, "hax"), ground_of(ref, "hax")
    assert gv[0] == gr[0], (gv, gr)
    step("pickup", "refusal: beyond the maximum", verb, ref, lambda s: s.cmd(f"pickup {gv[0]} 0.0001"), lambda s, rep: None, noop=True, expect="err far", nopos=True) if gv else None
    step("pickup", "an axe from the floor: verb vs click on the item", verb, ref, lambda s: s.cmd(f"pickup {gv[0]}"),
         lambda s, rep: (s.cmd(f"move {gr[1]} {gr[2]}"), time.sleep(0.6), s.cmd(f"click {gr[1]} {gr[2]}")), wait=5.0, expect="{", nopos=True)
    for s in (verb, ref):      # a purse over the level's cap (clvl x 10000) takes no more gold: bring it under
        s.cmd("debug stat 14 100")
    for s in (verb, ref):      # the pile lands at a fixed spot, not at the feet: stand 3 cells from it
        s.cmd("debug give gld"); time.sleep(0.6)
        piles = [l.split("\t") for l in s.cmd("ground").splitlines() if l.startswith("gld")]
        s.cmd(f"debug warp {float(piles[-1][5]) + 3:.2f} {float(piles[-1][6]):.2f}"); time.sleep(0.8)
    try:
        gdv, gdr = ground_of(verb, "gld"), ground_of(ref, "gld")
        step("pickup", "a gold pile: verb vs click on it", verb, ref, lambda s: s.cmd(f"pickup {gdv[0]}"),
             lambda s, rep: (s.cmd(f"move {gdr[1]} {gdr[2]}"), time.sleep(0.6), s.cmd(f"click {gdr[1]} {gdr[2]}")), wait=6.0, expect="{", nopos=True)
    except AssertionError as e:
        print("SKIPPED gold pile: " + str(e)[:80])
    step("pickup", "refusal: no such item on the floor", verb, ref, lambda s: s.cmd("pickup 99999"), lambda s, rep: None, noop=True, expect="err item", nopos=True)
    # ---- waypoint: Rogue Encampment -> Cold Plains -> back -----------------------------------------------------------
    close_panels(verb); close_panels(ref)
    step("waypoint", "refusal: panel closed", verb, ref, lambda s: s.cmd("waypoint 3"), lambda s, rep: None, noop=True, expect="err closed", nopos=True)
    wv, wr = open_waypoint(verb), open_waypoint(ref)
    assert wv == wr
    step("waypoint", "refusal: that level (the camp)", verb, ref, lambda s: s.cmd("waypoint 1"), lambda s, rep: None, noop=True, expect="err here")
    step("waypoint", "refusal: no waypoint in that level", verb, ref, lambda s: s.cmd("waypoint 2"), lambda s, rep: None, noop=True, expect="err level")
    step("waypoint", "Rogue Encampment to Cold Plains", verb, ref, lambda s: s.cmd("waypoint 3"),
         lambda s, rep: s.cmd(f"cmd waypoint {wr} 3"), wait=4.0, expect="{")
    assert verb.cmd("debug level").split()[1] == "3", verb.cmd("debug level")
    close_panels(verb); close_panels(ref)
    wv, wr = open_waypoint(verb), open_waypoint(ref)
    step("waypoint", "Cold Plains to Stony Field (act 1, a second pair)", verb, ref, lambda s: s.cmd("waypoint 4"),
         lambda s, rep: s.cmd(f"cmd waypoint {wr} 4"), wait=4.0, expect="{")
    close_panels(verb); close_panels(ref)
    wv, wr = open_waypoint(verb), open_waypoint(ref)
    step("waypoint", "Stony Field back to the camp", verb, ref, lambda s: s.cmd("waypoint 1"),
         lambda s, rep: s.cmd(f"cmd waypoint {wr} 1"), wait=4.0, expect="{")
    close_panels(verb); close_panels(ref)
    # an inactive waypoint: a third session without `debug wp all`
    fresh = Session(["--lab-verbs"])
    try:
        open_waypoint(fresh)
        got = fresh.cmd("waypoint 3")
        assert got.startswith("err inactive"), got
        print("OK   waypoint refusal: inactive waypoint -> " + got.strip())
    finally:
        fresh.close()

    # ---- portal: cast in the field, enter, come back -----------------------------------------------------------------
    for s in (verb, ref):
        s.cmd("debug goto 2"); time.sleep(2.0)
    tsc = give(verb, "tsc", "pack"); assert give(ref, "tsc", "pack") == tsc
    for s in (verb, ref):      # a Scroll of Town Portal used from the pack (UseItem, what a right-click sends); the tome's cast is `cmd skill`
        s.cmd(f"cmd use {tsc}")
    time.sleep(2.0)
    pv = jline(verb.cmd("portal"))["portals"]; pr = jline(ref.cmd("portal"))["portals"]
    assert pv and pv == pr, ("no town portal after the cast", pv, pr)
    here = next(p for p in pv if p["here"])
    step("portal", "field to town: verb vs interact -2000-k", verb, ref, lambda s: s.cmd(f"portal {here['which']}"),
         lambda s, rep: s.cmd(f"cmd interact {-2000 - here['which']}"), wait=6.0, expect="{")
    pv = jline(verb.cmd("portal"))["portals"]
    twin = next(p for p in pv if p["here"])
    step("portal", "town to field (the twin)", verb, ref, lambda s: s.cmd(f"portal {twin['which']}"),
         lambda s, rep: s.cmd(f"cmd interact {-2000 - twin['which']}"), wait=6.0, expect="{")
    step("portal", "refusal: no such portal", verb, ref, lambda s: s.cmd("portal 13"), lambda s, rep: None, noop=True, expect="err none")
    other = next((p for p in jline(verb.cmd("portal"))["portals"] if not p["here"]), None)
    if other:
        step("portal", "refusal: the portal stands in another level", verb, ref, lambda s: s.cmd(f"portal {other['which']}"), lambda s, rep: None, noop=True, expect="err elsewhere")

finally:
    verb.close(); ref.close()

bad = [(v, n, p) for v, n, p in results if p]
print(f"{len(results)} steps, {len(bad)} with differences")
for v, n, p in bad:
    print("DIFF", v, n, p)
sys.exit(1 if bad else 0)
