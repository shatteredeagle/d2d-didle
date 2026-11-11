#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""`cursor off` leaves the pointer sprite out of the drawn frame and `cursor on` draws it again; the verb changes
nothing else (the same screen gives the same frame once the pointer is back). Usage: cursor_verb_d2d.py
<path-to-d2d>. Skips without MPQs."""
import os, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)

home = tempfile.mkdtemp(prefix="d2d_cursor_")
os.makedirs(os.path.join(home, ".config/d2d/save"))
sock = os.path.join(tempfile.gettempdir(), f"d2d_cursor_{os.getpid()}.sock")
proc = subprocess.Popen([d2d, "--headless", "--no-save", "--seed", "3", "--data", data, "--devctl", sock,
                         "--start-screen", "charselect"], env=dict(os.environ, HOME=home))

def cmd(line):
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

def shot(name):
    path = os.path.join(home, name)
    assert cmd(f"screenshot {path}").startswith("ok"), name
    with open(path, "rb") as f:
        return f.read()

try:
    for _ in range(300):
        if os.path.exists(sock):
            break
        assert proc.poll() is None, "d2d exited during startup"
        time.sleep(0.1)
    assert cmd("move 400 300").startswith("ok")          # the pointer in the middle of the screen
    for bad in ("cursor", "cursor hide", "cursor off now"):
        assert cmd(bad).startswith("err cursor on|off"), (bad, cmd(bad))
    drawn = shot("on.png")
    assert cmd("cursor off") == "ok\n"
    hidden = shot("off.png")
    assert hidden != drawn, "cursor off changed nothing: the pointer is still in the frame"
    assert shot("off2.png") == hidden, "two frames of the same still screen differ without the pointer"
    assert cmd("move 100 100").startswith("ok")          # the pointer still moves; it is just not drawn
    assert shot("off3.png") == hidden, "a moved pointer shows in a cursor-off frame"
    assert cmd("move 400 300").startswith("ok")
    assert cmd("cursor on") == "ok\n"
    assert shot("on2.png") == drawn, "cursor on does not give the frame from before back"
    print("ok: cursor off leaves the pointer out of the frame and changes nothing else")
finally:
    proc.terminate()
    proc.wait(10)
    if os.path.exists(sock):
        os.unlink(sock)
