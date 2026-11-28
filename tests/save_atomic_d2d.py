#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""didle lab patch (atomic save, 2026-11-28): a save that fails to write
leaves the live .d2s byte-identical and loadable.

Run 1 makes a hero (--start-screen ingame), sets gold 777 and saves twice:
the file is whole and the .d2s.bak is the first of the two saves. Run 2
starts with D2D_SAVE_FAIL_AFTER=100 (the save_file.hpp hook: ENOSPC after
100 bytes), loads the hero, sets gold 999 and saves: the verb answers err
with errno 28, the .d2s and .bak are byte-identical to before, no .tmp is
left; quitting (which saves again) changes nothing either. Run 3 without the
hook loads the hero with gold 777. Usage: save_atomic_d2d.py <d2d>. Skips
without MPQs."""
import os, re, shutil, socket, struct, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)

home = tempfile.mkdtemp(prefix="d2d_saveatomic_")
saves = os.path.join(home, ".config/d2d/save")
os.makedirs(saves)
sock = os.path.join(tempfile.gettempdir(), f"d2d_saveatomic_{os.getpid()}.sock")
NAME = "Atomy"
live, bak, tmp = (os.path.join(saves, NAME + ext) for ext in (".d2s", ".d2s.bak", ".d2s.tmp"))


def read(path):
    with open(path, "rb") as f:
        return f.read()


def whole(b):
    """magic, size field, checksum (character_store.hpp whole_save)."""
    if len(b) < 0x10:
        return False
    magic, _, size, checksum = struct.unpack_from("<IIII", b, 0)
    total = 0
    for i, v in enumerate(b):
        total = (((total << 1) | (total >> 31)) & 0xFFFFFFFF) + (0 if 0x0C <= i < 0x10 else v)
        total &= 0xFFFFFFFF
    return magic == 0xAA55AA55 and size == len(b) and checksum == total


class D2D:
    def _log(self):
        self.log_path = os.path.join(home, f"d2d-{len(runs)}.log")
        self.log = open(self.log_path, "w")
        return self.log

    def __init__(self, extra, env_extra=None):
        if os.path.exists(sock):
            os.unlink(sock)
        env = dict(os.environ, HOME=home, **(env_extra or {}))
        self.proc = subprocess.Popen([d2d, "--headless", "--seed", "3", "--data", data, "--devctl", sock, "--lab-verbs"] + extra,
                                     env=env, stdout=self._log(), stderr=subprocess.STDOUT)
        for _ in range(300):
            if os.path.exists(sock):
                break
            assert self.proc.poll() is None, "d2d exited during startup"
            time.sleep(0.1)

    def cmd(self, line):
        with socket.socket(socket.AF_UNIX) as s:
            s.settimeout(10)
            s.connect(sock)
            s.sendall((line + "\n").encode())
            out = ""
            while not out.endswith("\n") or not out.rsplit("\n", 2)[-2].startswith(("ok", "err")):
                chunk = s.recv(4096)
                assert chunk, f"{line!r}: closed after {out!r}"
                out += chunk.decode()
        return out

    def frame(self):
        return int(self.cmd("info").split("frame=")[1].split()[0])

    def frames(self, n):
        want = self.frame() + n
        deadline = time.time() + 10 + n / 10
        while self.frame() < want:
            assert time.time() < deadline, f"stuck waiting for frame {want}"
            time.sleep(0.005)

    def state(self):
        return dict(re.findall(r"(\w+)=(.*?)(?= \w+=|$)", self.cmd("state").split("\n")[0]))

    def quit(self):
        self.cmd("quit")
        self.proc.wait(timeout=20)
        self.log.close()
        with open(self.log_path, errors="replace") as f:
            return self.proc.returncode, f.read()


runs = []
try:
    # Run 1: a new hero, gold 777, two saves.
    g = D2D(["--start-screen", "ingame", "--start-class", "1", "--start-name", NAME]); runs.append(g)
    g.frames(10)
    st = g.state()
    assert st["screen"] == "ingame" and st["name"] == NAME, st
    g.cmd("debug stat 14 777"); g.frames(2)
    assert g.cmd("save").startswith("ok")
    first = read(live)
    g.cmd("debug stat 14 778"); g.frames(2)
    assert g.cmd("save").startswith("ok")
    g.cmd("debug stat 14 777"); g.frames(2)
    assert g.cmd("save").startswith("ok")
    rc, _ = g.quit()
    assert rc == 0, rc
    good, good_bak = read(live), read(bak)
    assert whole(good) and whole(good_bak), "run 1: the save or its .bak is not whole"
    assert not os.path.exists(tmp)
    print(f"run 1: {NAME}.d2s {len(good)} bytes whole, .bak {len(good_bak)} bytes whole")

    # Run 2: every save-file write fails after 100 bytes.
    g = D2D(["--start-screen", "charselect"], {"D2D_SAVE_FAIL_AFTER": "100"}); runs.append(g)
    g.frames(2)
    g.cmd("click 690 555"); g.frames(10)
    st = g.state()
    assert st["screen"] == "ingame" and st["name"] == NAME and st["gold"] == "777", st
    g.cmd("debug stat 14 999"); g.frames(2)
    answer = g.cmd("save")
    assert answer.startswith("err") and "errno 28" in answer, answer
    assert read(live) == good and read(bak) == good_bak and not os.path.exists(tmp), "run 2: a failed save changed the files"
    rc, out = g.quit()
    assert read(live) == good and read(bak) == good_bak and not os.path.exists(tmp), "run 2: quitting changed the files"
    assert "SAVE FAILED" in out, "run 2: no error line in the log"
    print(f"run 2: save answered {answer.strip()!r}; .d2s and .bak byte-identical; quit rc {rc}")

    # Run 3: the kept hero loads with its old gold.
    g = D2D(["--start-screen", "charselect"]); runs.append(g)
    g.frames(2)
    g.cmd("click 690 555"); g.frames(10)
    st = g.state()
    assert st["screen"] == "ingame" and st["name"] == NAME and st["gold"] == "777", st
    rc, _ = g.quit()
    assert rc == 0, rc
    print("OK: a failed save keeps the previous .d2s and .bak; the hero loads")
finally:
    for g in runs:
        if g.proc.poll() is None:
            g.proc.kill()
    shutil.rmtree(home, ignore_errors=True)
    if os.path.exists(sock):
        os.unlink(sock)
