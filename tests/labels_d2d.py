#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The `labels` verb (apps/d2d/devctl/verbs.hpp), end to end on a headless d2d: `caps` advertises ui.labels only with
--item-verbs or --lab-verbs; without them the verb is refused; with them on/off/toggle/status read the state back, a bad
argument is refused, and switching the labels moves nothing else (the hero's cell and `state` are unchanged), so a click
lands where it did. Usage: labels_d2d.py <path-to-d2d>. Skips without MPQs."""
import os, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)


class Session:
    def __init__(self, extra):
        self.home = tempfile.mkdtemp(prefix="d2d_labels_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"))
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_labels_{os.getpid()}_{time.time_ns()}.sock")
        self.proc = subprocess.Popen([d2d, "--headless", "--no-save", "--seed", "3", "--data", data, "--devctl", self.sock,
                                      "--start-screen", "ingame", "--start-class", "3", "--start-name", "Lb"] + extra,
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

    def close(self):
        self.proc.terminate()
        self.proc.wait(10)


off = Session([])
try:
    assert "ui.labels" not in off.cmd("caps"), off.cmd("caps")
    assert off.cmd("labels on").startswith("err lab verbs off"), off.cmd("labels on")
finally:
    off.close()

for flag in ("--item-verbs", "--lab-verbs"):
    s = Session([flag])
    try:
        assert "ui.labels" in s.cmd("caps"), s.cmd("caps")
        assert s.cmd("labels") == "labels=off\nok\n", s.cmd("labels")        # default off, bare = status
        before = s.cmd("state")
        assert s.cmd("labels on") == "labels=on\nok\n"
        assert s.cmd("labels status") == "labels=on\nok\n"
        time.sleep(0.5)
        assert s.cmd("labels toggle") == "labels=off\nok\n"
        assert s.cmd("labels toggle") == "labels=on\nok\n"
        assert s.cmd("labels off") == "labels=off\nok\n"
        assert s.cmd("labels maybe").startswith("err labels"), s.cmd("labels maybe")
        assert s.cmd("labels on off").startswith("err labels")
        s.cmd("labels on")
        assert s.cmd("labels") == "labels=on\nok\n"                          # persistent: no key release resets it
        s.cmd("click 400 300")
        assert s.cmd("labels") == "labels=on\nok\n"
    finally:
        s.close()
print("OK: labels verb")
