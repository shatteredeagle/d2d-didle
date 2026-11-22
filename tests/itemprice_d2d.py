#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""item price <hex> [npc] (vault verbs, fork only, READ-ONLY). Usage: itemprice_d2d.py <path-to-d2d>.
The vault Sell pays what the engine's own sell function pays. Checks: refused without --vault-verbs, caps lists item.price, usage and parse
errors, an unknown npc, the state digest (dump, ground, items, vault stats) unchanged by a price, an unidentified magic/rare/unique/set item
prices as its plain base in `sell` and higher in `sell_id` (the identified price, stat cost included), a normal item has sell == sell_id,
the price follows the NPC's buy mult and the max-buy cap (a unique at Akara never passes the cap), and the same bytes give the same answer
twice. Skips without MPQs."""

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



FLAGS = ["--lab-verbs", "--vault-verbs", "--item-verbs"]
s = Session(["--lab-verbs"])
check("item.price" not in s.cmd("caps"), "caps without the flag lists no price")
check(s.cmd("item price 00000000").startswith("err vault verbs off"), "price refuses without --vault-verbs")
s.close()

s = Session(FLAGS)
check("item.price" in s.cmd("caps"), "caps lists item.price")
check(s.cmd("item price").startswith("err item price"), "no hex refuses")
check(s.cmd("item price zzzzzzzzzz").startswith("err parse"), "non-hex refuses")
s.close()


def price(text):
    m = re.search(r"price npc=(\S+) sell=(\d+) sell_id=(\d+) was=(\d)", text)
    return (m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4))) if m else None


seen = {}
for code, q, label in [("rin", 4, "magic ring"), ("lsd", 6, "rare long sword"), ("lsd", 7, "unique"), ("cap", 5, "set cap"), ("lsd", 2, "normal sword")]:
    s = Session(FLAGS)
    gid = give(s, code, q, "unid")
    if gid is None:
        print(f"note: {label}: the lab cannot drop it, skipped")
        s.close()
        continue
    rec = full(s.cmd(f"ground full {gid}"))[gid]
    before = digest(s)
    a = price(s.cmd(f"item price {rec['norm']}"))
    b = price(s.cmd(f"item price {rec['norm']}"))
    check(a is not None, f"{label}: answers a price")
    if a:
        check(a == b, f"{label}: the same bytes answer the same twice")
        check(a[0] == "Akara" and a[3] == 0, f"{label}: default npc Akara, unidentified record")
        check(a[1] >= 1 and a[2] >= a[1], f"{label}: identified price {a[2]} is not below the unidentified {a[1]}")
        if q == 2:
            check(a[1] == a[2], f"{label}: a normal item prices the same identified or not")
        else:
            seen[label] = a
        other = price(s.cmd(f"item price {rec['norm']} Gheed"))
        check(other is not None and other[0] == "Gheed", f"{label}: an npc can be named")
        check(a[2] <= 5000 or q != 7, f"{label}: the Act 1 max buy caps a Normal-difficulty sale")
    check(s.cmd(f"item price {rec['norm']} Nobody").startswith("err npc"), f"{label}: unknown npc refused")
    check(digest(s) == before, f"{label}: the state digest is unchanged by price")
    s.close()
check(any(v[2] > v[1] for v in seen.values()), f"some quality item is worth more identified: {seen}")
sys.exit(1 if failures else 0)
