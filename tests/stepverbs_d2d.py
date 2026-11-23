#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Step verbs (stepverbs-20261123, private fork only): debug spawn super <name|index> [group] (also debug spawn <name> for a superunique), debug object add <class> [x y], debug object state <index> <mode>; gated without --lab-verbs. Usage: stepverbs_d2d.py <path-to-d2d>. Skips without MPQs."""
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
    check(lab.cmd("debug goto 2").startswith("ok"), "goto the Blood Moor (a monster level)")
    time.sleep(2.0)
    r = lab.cmd("debug spawn super countess")
    check(r.startswith("ok spawned=1 ") and "super=" in r and "tc=" in r, f"spawn super countess: {r!r}")
    check("Countess" in r, f"the Countess by name: {r!r}")
    r = lab.cmd("debug spawn fangskin")
    check(r.startswith("ok spawned=1 ") and "Fangskin" in r, f"spawn fangskin falls back to the superunique: {r!r}")
    r = lab.cmd("debug spawn super bishibosh group")
    check(r.startswith("ok spawned=1 ") and "minions=" in r, f"spawn super with group: {r!r}")
    check(lab.cmd("debug spawn super nosuchboss").startswith("err no such superunique"), "unknown superunique refused")
    check(lab.cmd("debug spawn zombie1 1").startswith("ok spawned=1"), "plain spawn still works")
    # objects
    r = lab.cmd("debug object add 108")
    m = re.search(r"index=(\d+) class=108 .*operate_fn=(\d+) mode=(\w+)", r)
    check(r.startswith("ok index=") and m, f"object add 108: {r!r}")
    idx = int(m.group(1))
    check(any(l.split("\t")[0] == str(idx) and l.split("\t")[1] == "108" for l in lab.cmd("debug objectlist").split("\n") if "\t" in l), "objectlist has it")
    r = lab.cmd(f"debug object state {idx} OP hidden")
    check("mode=OP" in r and "hidden=1" in r, f"object state OP hidden: {r!r}")
    r = lab.cmd(f"debug object state {idx} NU shown")
    check("mode=NU" in r and "hidden=0" in r, f"object state NU shown: {r!r}")
    check(lab.cmd(f"debug object state {idx} XX").startswith("err mode"), "bad mode refused")
    check(lab.cmd("debug object add 999999").startswith("err no such object class"), "bad class refused")
finally:
    lab.close()

plain = Session([])
try:
    for v in ("debug spawn super countess", "debug object add 108", "debug object state 0 OP"):
        check(plain.cmd(v).startswith("err lab verbs off"), f"{v} gated without --lab-verbs")
finally:
    plain.close()
print("stepverbs_d2d: all ok")
