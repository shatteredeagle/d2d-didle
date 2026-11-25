#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Direct equip verbs (apps/d2d/devctl/direct_equip.hpp): item equipdirect / unequipdirect / wearset. Usage: devp29_d2d.py <path-to-d2d>.
Covers: the flag and the measured-run refusal, ten pieces in one call (timed), a swap that returns the old hex, a
two-hander that removes the shield, refusal reasons, an unidentified unit refused (and forced with identified=1), the
hex round trip (unequip -> equip keeps the unit byte for byte, mods included), charms, wearset order and
per-piece results. Skips without MPQs."""
import os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib.util
spec = importlib.util.spec_from_file_location("vv", os.path.join(os.path.dirname(os.path.abspath(__file__)), "vault_verbs_d2d.py"))
src = open(spec.origin).read().split("VERBS = [")[0]   # Session, full, give, capture helpers only
ns = {"__name__": "vv", "__file__": spec.origin}
exec(compile(src, spec.origin, "exec"), ns)
Session, full, give, capture = ns["Session"], ns["full"], ns["give"], ns["capture"]
failures = []


def check(cond, what):
    if not cond:
        failures.append(what)
        print("FAIL:", what)


def mk(s, code, q=2, force=False):
    gid = give(s, code, q)
    if gid is None:
        return None
    rec = capture(s, gid)
    rec["code"] = code
    return rec


def vw(text):
    """The unit's own fields: the ground line's `at=` prefix and the colour suffix are not part of the unit."""
    return re.sub(r" inv_tint=.*$", "", re.sub(r"^at=\S+ ", "", text))


def worn(s):
    time.sleep(0.3)   # `items` reads the session copy, which the next frame refreshes from the world (the verbs change the world)
    rows = {}
    for m in re.finditer(r"^\[(\w+) loc=1 slot=(\d+) .*?id=(\d+)", s.cmd("items"), re.M):
        rows[int(m.group(2))] = (m.group(1), int(m.group(3)))
    return rows


def eq(s, rec, slot, extra=""):
    r = s.cmd(f"item equipdirect {rec['raw']} {slot} {extra}".strip())
    m = re.match(r"ok equipped (\w+) id=(\d+) removed=(\S*)(?: removed_norm=(\S*))?", r)
    return r.strip(), (m and dict(slot=m.group(1), id=int(m.group(2)), removed=[x for x in m.group(3).split(",") if x],
                                   norm=[x for x in (m.group(4) or "").split(",") if x]))


# 1. flags
s = Session([])
check(s.cmd("item equipdirect 00000000 1").startswith("err lab verbs off"), "equipdirect refuses without a flag")
check(s.cmd("item unequipdirect 1").startswith("err lab verbs off"), "unequipdirect refuses without a flag")
check(s.cmd("item wearset 1=00000000").startswith("err lab verbs off"), "wearset refuses without a flag")
s.close()
s = Session(["--lab-verbs"])
check("item.equipdirect" in s.cmd("caps"), "caps lists item.equipdirect with --lab-verbs")
s.close()
os.environ["D2D_MEASURED_RUN"] = "1"
s = Session(["--lab-verbs"])
check(s.cmd("item equipdirect 00000000 1").startswith("err measured run"), "equipdirect refuses in a measured run")
check(s.cmd("item wearset 1=00000000").startswith("err measured run"), "wearset refuses in a measured run")
s.close()
del os.environ["D2D_MEASURED_RUN"]

# 2. the verbs: a Paladin raised so stats and level never stop a normal piece
s = Session(["--lab-verbs", "--vault-verbs"], cls=3)
for st, v in ((12, 60), (0, 150), (2, 150)):
    s.cmd(f"debug stat {st} {v}")
time.sleep(0.5)
head = mk(s, "cap"); head2 = mk(s, "skp"); torso = mk(s, "qui"); sword = mk(s, "ssd"); shield = mk(s, "buc")
belt = mk(s, "lbl"); boots = mk(s, "lbt"); gloves = mk(s, "lgl"); ring = mk(s, "rin", 4); ring2 = mk(s, "rin", 4); amu = mk(s, "amu", 4)
two = mk(s, "2hs")
for name, rec in dict(head=head, torso=torso, sword=sword, shield=shield, belt=belt, boots=boots, gloves=gloves, two=two).items():
    check(rec is not None, f"gave {name}")
print("rings", bool(ring), "amulet", bool(amu), "unidentified rings:", [r and "id'd=0" in r["view"] for r in (ring, ring2, amu)])

# 2a. one piece, mods intact (view compares the whole property list), id'd as in the hex
r, o = eq(s, torso, 3)
check(o and o["slot"] == "3" and o["removed"] == [], f"equipdirect torso: {r}")
w = worn(s)
check(3 in w and w[3][0] == "qui", "the torso is worn after one call")
cur = full(s.cmd(f"item full {o['id']}"))[o["id"]]
check(vw(cur["view"]) == vw(torso["view"]), "mods intact: the worn unit's view equals the recorded one")
check("id'd=1" in cur["view"] or "id'd=1" not in torso["view"], "an identified unit stays identified")

# 2b. swap returns the old hex; the new one is worn
r, o = eq(s, head, 1)
r2, o2 = eq(s, head2, 1)
check(o2 and len(o2["removed"]) == 1, f"swap returns the old unit: {r2}")
check(o2 and o2["norm"] == [head["norm"]], "the returned norm equals the first cap's norm")
check(worn(s).get(1, ("",))[0] == "skp", "the new unit is worn after the swap")

# 2c. round trip: unequip -> equip is the same unit
r = s.cmd("item unequipdirect 3")
m = re.match(r"ok unequipped 3 id=(\d+) hex=(\w+) norm=(\w+)", r)
check(m and m.group(3) == torso["norm"], f"unequipdirect returns the unit's norm: {r.strip()[:80]}")
check(3 not in worn(s), "the torso is gone from the body")
r, o = eq(s, dict(raw=m.group(2)), 3)
check(o is not None, f"re-equip the returned hex: {r[:80]}")
back = full(s.cmd(f"item full {o['id']}"))[o["id"]]
check(back["norm"] == torso["norm"] and vw(back["view"]) == vw(torso["view"]), "round trip: same norm and same view")
check(s.cmd("item unequipdirect 3").startswith("ok") and s.cmd("item unequipdirect 3").startswith("err empty"), "second unequip of an empty slot: err empty")

# 2d. hands: sword + shield, then a two-hander removes both, then a shield removes the two-hander
eq(s, sword, 4); eq(s, shield, 5)
check(set(worn(s)) >= {4, 5}, "sword and shield worn")
r, o = eq(s, two, 4)
check(o and len(o["removed"]) == 2, f"a two-hander removes sword and shield: {r[:100]}")
check(5 not in worn(s) and worn(s).get(4, ("",))[0] == "2hs", f"only the two-hander is worn in the hands: {worn(s)}")
shield2 = mk(s, "buc")
r, o = eq(s, shield2, 5)
check(o and len(o["removed"]) == 1, f"a shield removes the two-hander: {r[:100]}")

# 2e. refusals
check(s.cmd(f"item equipdirect {torso['raw']} 4").startswith("err slot"), "armour into a hand slot: err slot")
check(s.cmd("item equipdirect zz 3").startswith("err parse"), "bad hex: err parse")
check(s.cmd(f"item equipdirect {torso['raw']} 13").startswith("err slot"), "slot 13: err slot")
orb = mk(s, "ob1")
if orb:
    check(s.cmd(f"item equipdirect {orb['raw']} 5").startswith("err class"), "a Sorceress orb on a Paladin: err class")
plate = mk(s, "plt")
s2 = Session(["--lab-verbs", "--vault-verbs"], cls=3)
plate2 = mk(s2, "plt")
r = s2.cmd(f"item equipdirect {plate2['raw']} 3")
check(r.startswith("err str") or r.startswith("err level"), f"plate mail at clvl 1: err str|level ({r.strip()[:60]})")
s2.close()
un = mk(s, "amu", 4)   # a magic amulet comes unidentified
if un:
    r = s.cmd(f"item equipdirect {un['raw']} 2")
    if "id'd=0" in un["view"]:
        check(r.startswith("err identified"), f"an unidentified unit is refused: {r.strip()[:60]}")
        r = s.cmd(f"item equipdirect {un['raw']} 2 identified=1")
        check(r.startswith("ok equipped 2"), f"identified=1 forces it: {r.strip()[:60]}")
        mm = re.match(r"ok equipped 2 id=(\d+)", r)
        check(mm and "id'd=1" in s.cmd(f"item full {mm.group(1)}"), "the forced unit is identified")
check(s.cmd("item equipdirect").startswith("err parse"), "usage error")

# 2f. wearset: ten pieces, one call, under one second
s.cmd("debug clearinv")
for slot in (1, 3, 4, 5, 8, 9, 10):
    s.cmd(f"item unequipdirect {slot}")
pieces = [("3", torso), ("1", head), ("10", gloves), ("9", boots), ("8", belt), ("5", shield), ("4", sword)]
if ring and amu:
    pieces += [("2", amu), ("6", ring), ("7", ring2)]
cmd = "item wearset identified=1 " + " ".join(f"{sl}={rec['raw']}" for sl, rec in pieces)   # the magic rings and amulet come unidentified from `debug give`
t0 = time.time()
r = s.cmd(cmd)
dt = time.time() - t0
check(r.rstrip().splitlines()[-1].startswith(f"ok wearset applied={len(pieces)}/{len(pieces)}"), f"wearset applied all: {r.strip().splitlines()[-1][:80]}")
check(dt < 1.0, f"{len(pieces)} pieces in one call took {dt:.3f}s (< 1 s)")
print(f"wearset of {len(pieces)} pieces: {dt:.3f}s")
check(len(worn(s)) == len(pieces), f"{len(pieces)} units worn ({len(worn(s))})")
# a failing piece does not stop the others; a duplicate slot is named
r = s.cmd(f"item wearset 9={boots['raw']} 9={boots['raw']} 3=zz")
check("piece 1 slot=9 err" in r or "piece 0 slot=9 err" in r, f"duplicate slot in one call is refused: {r.strip()[:120]}")
check("piece 2 slot=3 err parse" in r, "a bad hex fails only its piece")
check(s.cmd("item wearset").startswith("err parse"), "empty wearset refused")
check(s.cmd("item wearset " + " ".join(f"3={torso['raw']}" for _ in range(13))).startswith("err parse"), "more than 12 refused")

# 2g. charms
ch = mk(s, "cm1")
if ch:
    r = s.cmd(f"item equipdirect {ch['raw']} charm")
    m = re.match(r"ok equipped charm id=(\d+) removed= at=", r)
    check(m is not None, f"a charm goes into the pack: {r.strip()[:80]}")
    if m:
        r = s.cmd(f"item unequipdirect charm {m.group(1)}")
        check(r.startswith("ok unequipped charm") and ch["norm"] in r, f"the charm comes back out: {r.strip()[:80]}")
s.close()
print("FAILED" if failures else "OK", len(failures))
sys.exit(1 if failures else 0)
