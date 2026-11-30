#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Lab verbs of labverbs-20261123, end to end on a headless d2d (d.idle fork only, not for upstream):
`debug merc hire <type> <level>`, `merc level <n>`, `merc heal`; `debug wp list` (the LIVE waypoint bits, equal to
`dump quests` waypoints); `debug quest words` (all 48 live words of the 3 difficulties, equal to `dump quests`);
`debug objectlist` (every object row); and that the three reads (and `warptriggers`) answer without --lab-verbs while
the merc writers do not. Usage: labverbs_d2d.py <path-to-d2d>. Skips without MPQs."""
import json, os, re, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)


class Session:
    def __init__(self, extra):
        self.home = tempfile.mkdtemp(prefix="d2d_labverbs_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"))
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_labverbs_{os.getpid()}_{time.time_ns()}.sock")
        self.proc = subprocess.Popen([d2d, "--headless", "--no-save", "--seed", "3", "--data", data, "--devctl", self.sock,
                                      "--start-screen", "ingame", "--start-class", "3", "--start-name", "Lv"] + extra,
                                     env=dict(os.environ, HOME=self.home), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(600):
            if os.path.exists(self.sock):
                break
            assert self.proc.poll() is None, "d2d exited during startup"
            time.sleep(0.1)
        for _ in range(300):
            if self.cmd("state").find("screen=ingame") >= 0:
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
                chunk = s.recv(4096)
                assert chunk, f"{line!r}: closed after {out!r}"
                out += chunk.decode()
        return out

    def merc(self):
        return json.loads(self.cmd("dump merc").split("\n")[0])["merc"]

    def quests(self):
        return json.loads(self.cmd("dump quests").split("\n")[0])["quests"]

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


lab = Session(["--lab-verbs"])
try:
    # merc: hire at a level, change the level, heal, kill, level while dead, revive
    r = lab.cmd("debug merc hire 0 7")
    check(r.startswith("ok present=1"), f"hire 0 7: {r!r}")
    check(lab.merc().get("level") == 7, f"dump merc level 7: {lab.merc().get('level')}")
    r = lab.cmd("debug merc level 15")
    check(r.startswith("ok level=15 "), f"merc level 15: {r!r}")
    life15 = int(re.search(r"life=(\d+)", r).group(1))
    check(lab.merc().get("level") == 15, "dump merc level 15")
    check(life15 > 40, f"a level 15 merc has more than the 40 life floor: {life15}")
    lab.cmd("debug merc hurt 5")
    r = lab.cmd("debug merc heal")
    check(re.search(r"life=(\d+)", r) and int(re.search(r"life=(\d+)", r).group(1)) == life15, f"heal restores full life: {r!r}")
    check(lab.cmd("debug merc hire 0 0").startswith("err level"), "hire level 0 refused")
    check(lab.cmd("debug merc hire 0 99").startswith("err level"), "hire level 99 refused")
    check(lab.cmd("debug merc level 0").startswith("err level"), "level 0 refused")
    lab.cmd("debug merc kill")
    time.sleep(3)
    r = lab.cmd("debug merc level 20")
    check(r.startswith("ok level=20 ") and "dead=1" in r, f"level while dead keeps it dead: {r!r}")
    r = lab.cmd("debug merc revive")
    check(r.startswith("ok present=1"), f"revive: {r!r}")
    check(lab.merc().get("level") == 20, "revived merc is level 20")

    # waypoints: live bits equal dump quests
    lab.cmd("debug wp all")
    r = lab.cmd("debug wp list")
    rows = [l.split("\t") for l in r.split("\n") if "\t" in l]
    mask = [int(x) for x in re.search(r"mask=([\d,]+)", r).group(1).split(",")]
    act = int(re.search(r"active=(\d)", r).group(1))
    check(len(rows) == 39 and all(x[2] == "1" for x in rows), "wp all: 39 rows, all active")
    check(mask[act] == lab.quests()["waypoints"][act], "wp list mask equals dump quests waypoints")
    # quest words: live
    lab.cmd("debug quest set 30 0x31")
    r = lab.cmd("debug quest words")
    lines = [l for l in r.split("\n") if "\t" in l]
    words = [[int(x) for x in l.split("\t")[1].split()] for l in lines]
    check(len(words) == 3 and all(len(w) == 48 for w in words), "quest words: 3 x 48")
    check(words[act][30] == 0x31, f"record 30 live: {words[act][30]}")
    check(words == lab.quests()["diff"], "quest words equal dump quests")
    # objectlist
    r = lab.cmd("debug objectlist")
    check(r.rstrip().endswith("ok"), "objectlist answers")
    check(all(len(l.split("\t")) == 9 for l in r.split("\n") if l and not l.startswith(("room", "ok"))), "objectlist rows have 9 columns")
finally:
    lab.close()

plain = Session([])
try:
    for v in ("debug wp list", "debug quest words", "debug objectlist", "debug warptriggers"):
        r = plain.cmd(v)
        check(not r.startswith("err lab verbs off"), f"{v} allowed without --lab-verbs")
    for v in ("debug merc level 5", "debug merc heal", "debug wp all"):
        check(plain.cmd(v).startswith("err lab verbs off"), f"{v} gated without --lab-verbs")
finally:
    plain.close()
print("labverbs_d2d: all ok")
