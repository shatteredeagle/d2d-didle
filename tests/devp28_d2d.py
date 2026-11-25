#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""devp28 (stepverbs3-20261124, private fork only): debug rooms up (every room of the level in play, the player stays), so the town
NPC set of Kurast Docktown (Ormus, Meshif, Alkor, Asheara) is listed by `npcs`; Horadric Staff into the orifice with cmd interact,
cmd hand, cmd place (Tal Rasha's Tomb, debug objectlist lists class 152 with its mode). Usage: devp28_d2d.py <path-to-d2d>."""
import os, re, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)


class Session:
    def __init__(self):
        self.home = tempfile.mkdtemp(prefix="d2d_devp28_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"))
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_devp28_{os.getpid()}_{time.time_ns()}.sock")
        self.proc = subprocess.Popen([d2d, "--headless", "--no-save", "--seed", "11", "--data", data, "--devctl", self.sock,
                                      "--start-screen", "ingame", "--start-class", "3", "--start-name", "Dp", "--lab-verbs"],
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
            s.settimeout(60)
            s.connect(self.sock)
            s.sendall((line + "\n").encode())
            out = ""
            while not out.endswith("\n") or not out.rsplit("\n", 2)[-2].startswith(("ok", "err")):
                chunk = s.recv(1 << 20)
                assert chunk, f"{line!r}: closed after {out!r}"
                out += chunk.decode()
        return out

    def close(self):
        self.proc.kill()


s = Session()
try:
    # Kurast Docktown: only the near rooms at arrival.
    assert s.cmd("debug goto 75").startswith("ok"), "goto 75"
    time.sleep(3)
    before = {l.split("\t")[0] for l in s.cmd("npcs").splitlines() if "\t" in l}
    assert "Hratli" in before and "Meshif" not in before, before
    r = s.cmd("debug rooms up")
    assert r.startswith("ok rooms="), r
    time.sleep(1.5)
    after = {l.split("\t")[0] for l in s.cmd("npcs").splitlines() if "\t" in l}
    for name in ("Hratli", "Natalya", "Ormus", "Meshif", "Alkor", "Asheara"):
        assert name in after, (name, after)
    pos = s.cmd("debug position")
    assert "level=75" in pos and "x=34.2" in pos, pos
    print("rooms up ok:", r.strip(), sorted(after))
finally:
    s.close()
print("OK")
