#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""item decode <hex> (vault verbs, fork only, READ-ONLY). Usage: itemdecode_d2d.py <path-to-d2d>.
The vault keeps the bytes of an UNIDENTIFIED item; `item decode` answers what the engine would show once it is identified, without creating
anything. Differential: a magic, a rare, a unique and a set item are dropped unidentified, their record is decoded, then the SAME bytes are
created in the pack and identified by the engine (`item identify`, a scroll); the decoded view and the engine's view must be equal except the
identified flag (0 differences). Also: the state digest (dump, ground, items, vault stats) is unchanged by a decode, errors, caps, the flag.
Skips without MPQs."""
import json, os, re, shutil, socket, subprocess, sys, tempfile, time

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


failures = []


def check(cond, what):
    if not cond:
        failures.append(what)
        print("FAIL:", what)


def full(text):
    rows = {}
    for m in re.finditer(r"^#(-?\d+) raw=(\w+) norm=(\w+) (.*)$", text, re.M):
        rows[int(m.group(1))] = dict(raw=m.group(2), norm=m.group(3), view=m.group(4))
    return rows


def give(s, code, q, extra=""):
    m = re.match(r"ok #(\d+)", s.cmd(f"debug give {code} {q} {extra}".strip()))
    return int(m.group(1)) if m else None


def digest(s):
    return [s.cmd(c) for c in ("dump player,items", "ground", "items", "vault stats")]


def strip_id(view):   # the identified flag, and the inventory colours only `item full` adds (a picture, not item data)
    return re.sub(r" inv_tint=-?\d+ inv_colour=-?\d+ inv_pic=-?\d+", "", re.sub(r"id'd=\d", "id'd=-", view)).strip()


# 1. the flag
s = Session(["--lab-verbs"])
check("item.decode" not in s.cmd("caps"), "caps without the flag lists no decode")
check(s.cmd("item decode 00000000").startswith("err vault verbs off"), "decode refuses without --vault-verbs")
s.close()

FLAGS = ["--lab-verbs", "--vault-verbs", "--item-verbs"]
s = Session(FLAGS)
check("item.decode" in s.cmd("caps"), "caps lists item.decode")
check(s.cmd("item decode").startswith("err item decode"), "no hex refuses")
check(s.cmd("item decode zzzzzzzzzz").startswith("err parse"), "non-hex refuses")
check(s.cmd("item decode abc").startswith("err parse"), "short hex refuses")
s.close()

# 2. the differential, 4 items: magic, rare, unique, set
cases = [("rin", 4, "magic ring"), ("lsd", 6, "rare long sword"), ("lsd", 7, "unique"), ("cap", 5, "set cap")]
compared = 0
for code, q, label in cases:
    s = Session(FLAGS)   # one session per case: a stack of scrolls from an earlier case must not decide the identify
    gid = give(s, code, q, "unid")
    if gid is None:
        print(f"note: {label}: the lab cannot drop it ({code} q{q}), skipped")
        s.close()
        continue
    rec = full(s.cmd(f"ground full {gid}"))[gid]
    before = digest(s)
    dec = s.cmd(f"item decode {rec['norm']}")
    check(digest(s) == before, f"{label}: state digest unchanged by the decode")
    check(dec.startswith("decode was=0 ") and "id'd=1" in dec, f"{label}: decode forces identified, was=0: {dec[:80]!r}")
    dview = dec.split(" ", 2)[2].split("\n")[0] if dec.startswith("decode") else ""
    check("props=" in dview and "nprops=0" not in dview, f"{label}: the bytes carry a property list ({dview[-80:]!r})")
    # the engine: a scroll first (its unit id is taken before the create picks max+1), then the same bytes created in the pack
    sc_reply = s.cmd("debug give isc pack")
    check(sc_reply.startswith("ok"), f"{label}: a scroll for the identify: {sc_reply.strip()}")
    r = s.cmd(f"item create {rec['norm']} inv")
    m = re.match(r"create id=(\d+)", r)
    check(bool(m), f"{label}: create {r.strip()}")
    if not m:
        s.close()
        continue
    nid = int(m.group(1))
    idr = s.cmd(f"item identify {nid}")
    check("identify id=" in idr, f"{label}: identify accepted: {idr.strip()}")
    view = ""
    for _ in range(40):
        time.sleep(0.25)
        view = full(s.cmd(f"item full {nid}")).get(nid, {}).get("view", "")
        if "id'd=1" in view:
            break
    check("id'd=1" in view, f"{label}: the engine identified it")
    check(strip_id(view) == strip_id(dview), f"{label}: decode == engine view\n  engine {view}\n  decode {dview}")
    compared += 1
    # decoding the identified bytes again changes nothing
    again = s.cmd(f"item decode {full(s.cmd(f'item full {nid}'))[nid]['norm']}")
    s.close()
    check(again.startswith("decode was=1 ") and strip_id(again.split(" ", 2)[2].split("\n")[0]) == strip_id(dview), f"{label}: decode of the identified bytes is the same")
check(compared >= 3, f"at least 3 items compared (got {compared})")

print("itemdecode_d2d:", "FAIL" if failures else f"ok ({compared} items, 0 differences)")
sys.exit(1 if failures else 0)
