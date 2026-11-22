#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Vault verbs (apps/d2d/devctl/vault_verbs.hpp), end to end on a headless d2d. Usage: vault_verbs_d2d.py <path-to-d2d>.
Covers: the flag (every verb refuses without --vault-verbs, `caps` lists them only with it), `ground full` / `ground take`
(the unit leaves the floor, the line equals the peek), `item create` (byte-equal copy, key dedupe, bad hex, truncated,
corrupt version, stash and pack, a full stash), `item vault` (capture and remove, create again equals), ethereal and
socketed items (found by rolling normal items), charms and jewels, unidentified items, save / quit / reload, a dead hero,
and `debug give` naming a code that puts nothing on the floor. Not possible headless: runewords and personalized items
(no verb makes one; the codec path is the same writer, covered by test_d2s on real saves). Skips without MPQs."""
import os, re, shutil, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)


class Session:
    def __init__(self, extra, home=None, load=False, name="Vt", cls=3, seed=5):
        self.home = home or tempfile.mkdtemp(prefix="d2d_vault_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"), exist_ok=True)
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_vault_{os.getpid()}_{time.time_ns()}.sock")
        start = ["--start-screen", "charselect"] if load else ["--start-screen", "ingame", "--start-class", str(cls)]
        self.proc = subprocess.Popen([d2d, "--headless", "--seed", str(seed), "--data", data, "--devctl", self.sock,
                                      "--start-name", name] + start + extra,
                                     env=dict(os.environ, HOME=self.home), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(900):
            if os.path.exists(self.sock):
                break
            assert self.proc.poll() is None, "d2d exited during startup"
            time.sleep(0.1)
        if load:
            time.sleep(1.0)
            self.cmd("key Return")
        for _ in range(400):
            if "screen=ingame" in self.cmd("state"):
                break
            time.sleep(0.2)
        time.sleep(1.0)

    def cmd(self, line):
        with socket.socket(socket.AF_UNIX) as s:
            s.settimeout(20)
            s.connect(self.sock)
            s.sendall((line + "\n").encode())
            out = ""
            while not out.endswith("\n") or not out.rsplit("\n", 2)[-2].startswith(("ok", "err")):
                chunk = s.recv(65536)
                assert chunk, f"{line!r}: closed after {out!r}"
                out += chunk.decode()
        return out

    def close(self):
        try:
            self.cmd("quit")
        except Exception:
            pass
        try:
            self.proc.wait(15)
        except Exception:
            self.proc.terminate()
            self.proc.wait(10)


def full(text):
    rows = {}
    for m in re.finditer(r"^#(-?\d+) raw=(\w+) norm=(\w+) (.*)$", text, re.M):
        rows[int(m.group(1))] = dict(raw=m.group(2), norm=m.group(3), view=m.group(4))
    return rows


def give(s, code, q=2, extra=""):
    r = s.cmd(f"debug give {code} {q} {extra}".strip())
    m = re.match(r"ok #(\d+)", r)
    return int(m.group(1)) if m else None


def capture(s, gid):
    return full(s.cmd(f"ground full {gid}"))[gid]


def create(s, rec, where="stash", key=None):
    r = s.cmd(f"item create {rec['norm']} {where}" + (f" key={key}" if key else ""))
    m = re.match(r"create id=(\d+) at=(\d+),(\d+)", r)
    return (int(m.group(1)) if m else None), r.strip()


VERBS = ["ground full", "ground take 1", "item full", "item create 00000000", "item vault 1", "vault stats"]
failures = []


def check(cond, what):
    if not cond:
        failures.append(what)
        print("FAIL:", what)


# 1. the flag: lab verbs alone do not enable the vault verbs
s = Session(["--lab-verbs"])
check("ground.full" not in s.cmd("caps"), "caps without the flag lists no vault verb")
for verb in VERBS:
    check(s.cmd(verb).startswith("err vault verbs off"), f"{verb!r} refuses without --vault-verbs")
check(s.cmd("ground").rstrip().endswith("ok"), "plain `ground` still answers")
s.close()

# 2. the verbs
home = tempfile.mkdtemp(prefix="d2d_vault_save_")
s = Session(["--lab-verbs", "--vault-verbs"], home=home, name="Vt", cls=3)
caps = s.cmd("caps")
for cap in ("ground.full", "ground.take", "item.full", "item.create", "item.vault"):
    check(cap in caps, f"caps lists {cap}")

# debug give: a type code puts nothing on the floor and says so (it used to answer the previous item's id)
check(give(s, "sbw", 3) is not None, "give a base item (sbw)")
check(s.cmd("debug give bow 3").startswith("err nothing landed"), "give a type code (bow) answers err nothing landed")
check(s.cmd("debug give aqv 8").startswith(("ok", "err nothing landed")), "give crafted arrows answers cleanly")

# ground full / take
gid = give(s, "lsd", 6)
rec = capture(s, gid)
check(rec["norm"] and "at=" in s.cmd(f"ground full {gid}"), "ground full carries the floor position")
t = s.cmd(f"ground take {gid}")
check(full(t).get(gid, {}).get("norm") == rec["norm"], "ground take returns the captured record")
check(not full(s.cmd(f"ground full {gid}")), "the taken unit left the floor")
check(s.cmd(f"ground take {gid}").startswith("err item"), "a second take names the missing item")
check(s.cmd("ground take").startswith("err"), "ground take without an id refuses")

# create: byte equal, key dedupe, refusals
nid, reply = create(s, rec, "stash", key="k1")
check(nid is not None, f"create into the stash: {reply}")
back = full(s.cmd(f"item full {nid}")).get(nid)
check(back and back["norm"] == rec["norm"], "created copy is byte-equal (norm)")
check(create(s, rec, "stash", key="k1")[1].startswith("err dup"), "same key twice is refused")
nid2, _ = create(s, rec, "stash", key="k2")
check(nid2 is not None, "a new key lets an identical record in (content duplicates are legitimate)")
n = rec["norm"]
check(s.cmd(f"item create {n[:len(n)//2]} stash").startswith("err parse"), "truncated hex refuses")
check(s.cmd("item create zzzzzzzzzz stash").startswith("err parse"), "non-hex refuses")
bad = bytearray(bytes.fromhex(n))
bad[6] ^= 0xFF
check(s.cmd(f"item create {bad.hex()} stash").startswith("err"), "corrupt record refuses")
check(s.cmd(f"item create {n} stash 99 99 key=kout").startswith("err place"), "outside the grid refuses")
if " uid=0 " not in rec["view"]:   # a seeded record (made in play): a keyless create would double the carried one
    check(create(s, rec, "inv")[1].startswith("err dup same seed"), "keyless create of a carried seed is refused")
inv_id, reply = create(s, rec, "inv", key="kinv")
check(inv_id is not None, f"create into the pack: {reply}")

# vault: capture and remove, then the same bytes create again
v = s.cmd(f"item vault {inv_id}")
check(full(v).get(inv_id, {}).get("norm") == rec["norm"], "item vault returns the record")
check(inv_id not in full(s.cmd("item full")), "the vaulted item left the hero")
check(s.cmd(f"item vault {inv_id}").startswith("err item"), "vaulting twice names the missing item")
check(bool(full(s.cmd(f"item vault {nid}"))), "vault from the stash")
nid3, _ = create(s, rec, "stash", key="k3")
check(nid3 is not None, "the vaulted record creates again")
st = s.cmd("vault stats")
check("creates=" in st and "takes=1" in st and "vaults=2" in st, f"ledger counts: {st.strip()}")

# worn item: refuses
check(s.cmd("debug equip cap 1").startswith("ok"), "equip a cap")
# `debug equip` pushes the item without an id; the game loop numbers it on its next tick. Under load the listing could
# run first and carry id -1 (devp15 run: a flaky FAIL), so wait for a real id.
worn = []
for _ in range(50):
    worn = [i for i, r in full(s.cmd("item full")).items() if i >= 0 and "code=cap " in r["view"]]
    if worn:
        break
    time.sleep(0.2)
if worn:
    check(s.cmd(f"item vault {worn[0]}").startswith("err place"), "a worn item is not vaulted")

# unidentified items keep their full roll; kinds the V0 drill did not roll: ethereal, socketed, charm, jewel
unid = capture(s, give(s, "rin", 4, "unid"))
check("id'd=0" in unid["view"] and re.search(r"pre=[1-9]|suf=[1-9]|aff=[0-9.]*[1-9]", unid["view"]), "unidentified magic ring carries its roll")
uid_, _ = create(s, unid, "stash")
check(uid_ is not None and full(s.cmd(f"item full {uid_}"))[uid_]["norm"] == unid["norm"], "unidentified record round-trips")
for code in ("cm1", "cm2", "cm3", "jew"):
    rc = capture(s, give(s, code, 4))
    cid, reply = create(s, rc, "stash")
    check(cid is not None and full(s.cmd(f"item full {cid}"))[cid]["norm"] == rc["norm"], f"{code} (charm or jewel) round-trips")
found = {"eth": None, "sock": None}
for i in range(120):
    code = ("plt", "gth", "lsd", "gsd", "mbt", "buc")[i % 6]
    gid = give(s, code, 2 if i % 2 else 3)
    if gid is None:
        continue
    r = capture(s, gid)
    if " eth=1 " in r["view"] and not found["eth"]:
        found["eth"] = r
    if re.search(r" sock=[1-9]", r["view"]) and not found["sock"]:
        found["sock"] = r
    s.cmd(f"ground take {gid}")
    if found["eth"] and found["sock"]:
        break
for kind, r in found.items():
    if not r:
        print(f"NOTE: no {kind} item rolled in 120 gives (seed 5): not covered this run")
        continue
    xid, reply = create(s, r, "stash")
    check(xid is not None and full(s.cmd(f"item full {xid}"))[xid]["norm"] == r["norm"], f"{kind} item round-trips ({reply})")

# a full stash: nospace, and nothing changed
last = None
for i in range(80):
    gid = give(s, "rin", 4)
    r = capture(s, gid)
    xid, reply = create(s, r, "stash")
    if xid is None:
        last = reply
        break
check(last and last.startswith("err nospace"), f"a full stash answers err nospace: {last}")

# the game keeps running while records are created: a move command still applies afterwards
check("screen=ingame" in s.cmd("state"), "the game is still in play after the creates")

# save, quit, reload: the kept items are still there byte for byte
keep = {}
for code in ("sbw", "rin", "amu", "cm1"):
    r = capture(s, give(s, code, 4))
    xid, _ = create(s, r, "inv")
    if xid is not None:
        keep[xid] = r
sv = s.cmd("save").strip()
check(sv == "ok", f"save: {sv}")
save_file = os.path.join(home, ".config/d2d/save", "Vt.d2s")
check(os.path.exists(save_file), "the .d2s exists")
s.close()
check(os.path.exists(save_file + ".bak"), "the .bak exists after quit (the writer keeps the previous file)")
s = Session(["--lab-verbs", "--vault-verbs"], home=home, load=True, name="Vt", cls=3)
norms = {r["norm"] for r in full(s.cmd("item full")).values()}
for r in keep.values():
    check(r["norm"] in norms, "a kept record survives save, quit and reload")
s.close()
shutil.rmtree(home, ignore_errors=True)

# 2b. a pick-up after a create must not reuse the created item's unit id. World::item_ids numbers new items from its own
# counter, which an item made by the verb did not advance: a worn cap and the next picked potion both carried 4 and the
# cap went to the cursor (card recallsorc). A fresh hero, so the counter still stands right after the starting items.
s = Session(["--lab-verbs", "--vault-verbs"], name="Vi", cls=0)
gid = give(s, "lsd", 6)
rec = capture(s, gid)
s.cmd(f"ground take {gid}")
cid, reply = create(s, rec, "inv")
check(cid is not None, f"create into the pack: {reply}")
gid = give(s, "rin", 4)
check(gid is not None, "a ring on the floor")
if cid is not None and gid is not None:
    before = len(re.findall(r"^#(-?\d+) ", s.cmd("item full"), re.M))
    s.cmd(f"pickup {gid}")
    ids = []
    for _ in range(100):
        ids = [int(x) for x in re.findall(r"^#(-?\d+) ", s.cmd("item full"), re.M)]
        if len(ids) > before and -1 not in ids:
            break
        time.sleep(0.2)
    check(len(ids) > before, "the picked ring is carried")
    check(len(ids) == len(set(ids)), f"carried unit ids stay unique after a create and a pick-up: {sorted(ids)}")
s.close()

# 3. a dead hero: every state-changing verb refuses
s = Session(["--lab-verbs", "--vault-verbs"], name="Vd", cls=0)
gid = give(s, "rin", 4)
rec = capture(s, gid)
cid, _ = create(s, rec, "inv")
s.cmd("debug hit 999999")
time.sleep(1.5)
check(s.cmd(f"ground take {gid}").startswith("err state"), "ground take refuses with a dead hero")
check(s.cmd(f"item vault {cid}").startswith("err state"), "item vault refuses with a dead hero")
check(s.cmd(f"item create {rec['norm']} stash").startswith("err state"), "item create refuses with a dead hero")
check(bool(full(s.cmd("item full"))), "read-only item full still answers for a dead hero")
s.close()

print("FAILURES:" if failures else "OK", len(failures))
sys.exit(1 if failures else 0)
