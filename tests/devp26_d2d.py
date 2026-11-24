#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""devp26 fixes (stepverbs2-20261124, private fork only): debug pads (teleport pad pairing), debug position, debug grid <n> raw,
debug warptriggers `exact` (a click point for a 0 x 0 Select box: Kurast Bazaar to the Ruined Temple), debug give j34 pack.
Usage: devp26_d2d.py <path-to-d2d>. Skips without MPQs."""
import json, math, os, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)


class Session:
    def __init__(self, extra):
        self.home = tempfile.mkdtemp(prefix="d2d_devp26_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"))
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_devp26_{os.getpid()}_{time.time_ns()}.sock")
        self.proc = subprocess.Popen([d2d, "--headless", "--no-save", "--seed", "11", "--data", data, "--devctl", self.sock,
                                      "--start-screen", "ingame", "--start-class", "3", "--start-name", "Dp"] + extra,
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
            s.settimeout(40)
            s.connect(self.sock)
            s.sendall((line + "\n").encode())
            out = ""
            while not out.endswith("\n") or not out.rsplit("\n", 2)[-2].startswith(("ok", "err")):
                chunk = s.recv(1 << 20)
                assert chunk, f"{line!r}: closed after {out!r}"
                out += chunk.decode()
        return out

    def position(self):
        return dict(kv.split("=") for kv in self.cmd("debug position").split()[1:])

    def close(self):
        self.proc.terminate()
        try:
            self.proc.wait(10)
        except subprocess.TimeoutExpired:
            self.proc.kill()


def check(cond, what):
    if not cond:
        raise AssertionError(what)
    print("ok:", what)


# Without --lab-verbs: the two reads answer, the writers do not.
s = Session([])
try:
    check(s.cmd("debug position").startswith("ok level="), "position is read-only")
    check(s.cmd("debug pads").strip() == "ok", "pads is read-only (no pads in town)")
    check(s.cmd("debug give j34 pack").startswith("err"), "give stays a lab verb")
finally:
    s.close()

s = Session(["--lab-verbs"])
try:
    # Arcane Sanctuary: the pad pairing and the grid
    s.cmd("debug goto 74")
    time.sleep(3)
    pads = [r.split("\t") for r in s.cmd("debug pads").splitlines() if r and not r.startswith("ok")]
    check(len(pads) >= 2, f"level 74 has {len(pads)} pads up")
    check(all(len(r) == 10 for r in pads), "pads rows have 10 columns")
    paired = [r for r in pads if int(r[5]) >= 0]
    check(paired, "at least one pad has a target")
    pad = paired[0]
    target = next(r for r in pads if r[0] == pad[5])
    check(target[5] == pad[0], f"the pair is mutual (pad {pad[0]} <-> {target[0]})")
    s.cmd(f"debug operate {pad[0]}")
    time.sleep(0.5)
    pos = s.position()
    check(abs(float(pos["x"]) - float(pad[8])) < 0.05 and abs(float(pos["y"]) - float(pad[9])) < 0.05,
          f"operating pad {pad[0]} put the hero on the landing spot {pad[8]},{pad[9]} (now {pos['x']},{pos['y']})")
    cooked = [r for r in s.cmd("debug grid 5").splitlines() if r and set(r) <= set(".#")]
    raw = [r for r in s.cmd("debug grid 5 raw").splitlines() if r and set(r) <= set(".#")]
    check(len(cooked) == len(raw) == 900 and len(raw[0]) == 900, "grid 5 and grid 5 raw are 900 x 900")
    check(sum(r.count("#") for r in raw) < sum(r.count("#") for r in cooked), "raw has fewer blocked subtiles than the unit grid")

    # Kurast Bazaar to the Ruined Temple: the one-pixel click
    s.cmd("debug goto 80")
    time.sleep(3)
    wt = json.loads(s.cmd("debug warptriggers").split("\n")[0])
    temple = next(w for w in wt["warps"] if w["to"] == 94)
    check(temple["select"][2:] == [0, 0] and temple["click"] == [], "the temple warp has a 0 x 0 Select box and no subtile click")
    check(temple["exact"] is not None, f"the temple warp has an exact click point {temple['exact']}")
    ux, uy = temple["unit"]
    s.cmd(f"debug warp {ux // 5 + 3} {uy // 5 + 5}")   # a few cells south, outside the reach
    time.sleep(0.5)
    before = s.position()
    s.cmd(f"cmd move {temple['exact'][0]:.6f} {temple['exact'][1]:.6f}")
    for _ in range(60):
        time.sleep(0.5)
        if s.position()["level"] == "94":
            break
    after = s.position()
    check(before["level"] == "80" and after["level"] == "94", f"cmd move on the exact point took the warp: {before['level']} -> {after['level']}")
    # a click on the subtile centre of the tile does not
    s.cmd("debug goto 80")
    time.sleep(3)
    s.cmd(f"debug warp {ux // 5 + 3} {uy // 5 + 5}")
    time.sleep(0.5)
    s.cmd(f"cmd move {(ux + 0.5) / 5:.4f} {(uy + 0.5) / 5:.4f}")
    time.sleep(8)
    check(s.position()["level"] == "80", "a click on the tile's subtile centre does not take it (as game.exe)")

    # Card C: the Jade Figurine into the pack
    r = s.cmd("debug give j34 pack")
    check(r.startswith("ok pack"), f"give j34 pack: {r.strip()}")
    items = s.cmd("items")
    check("Jade Figurine" in items, "the pack shows the Jade Figurine")
finally:
    s.close()
print("devp26_d2d PASS")
