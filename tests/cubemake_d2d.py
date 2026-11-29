#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# `cube make` on the game's own cubemain: headless d2d, no save. Gem and
# rune upgrades answer det=1 and their one output; owned=0 and no row are
# refused; the hero's `state` is the same after. Usage: cubemake_d2d.py D2D DATA
# (D2D_SOCK / D2D_SLOT_DIR from tools' slot wrapper, else a temp dir).
import os, socket, subprocess, sys, tempfile, time

d2d, data = sys.argv[1], sys.argv[2]
if not os.path.isdir(data):
    sys.exit(77)
work = os.environ.get("D2D_SLOT_DIR") or tempfile.mkdtemp(prefix="cubemake")
sock = os.environ.get("D2D_SOCK") or os.path.join(work, "d2d.sock")
GFR = "4a4d1000a0006500007a66260702"   # flawed ruby, norm, from tests/test_cube_make


def with_code(hex_norm, code):
    bits = []
    for b in bytes.fromhex(hex_norm):
        bits += [(b >> i) & 1 for i in range(8)]
    at = 16 + 32 + 10 + 3 + 4 + 4 + 4 + 3
    for k, ch in enumerate(code.ljust(4)):
        for i in range(8):
            bits[at + 8 * k + i] = (ord(ch) >> i) & 1
    out = bytearray()
    for i in range(0, len(bits), 8):
        out.append(sum(bit << j for j, bit in enumerate(bits[i:i + 8])))
    return out.hex()


def cmd(line):
    with socket.socket(socket.AF_UNIX) as s:
        s.settimeout(10)
        s.connect(sock)
        s.sendall((line + "\n").encode())
        buf = b""
        while True:
            chunk = s.recv(65536)
            if not chunk:
                break
            buf += chunk
            last = buf.decode(errors="replace").splitlines()[-1] if buf.endswith(b"\n") else ""
            if last == "ok" or last.startswith("err"):
                break
        return buf.decode()


assert with_code(GFR, "gfr") == GFR
log = open(os.path.join(work, "cubemake_d2d.log"), "w")
proc = subprocess.Popen([d2d, "--headless", "--seed", "3", "--data", data, "--devctl", sock, "--start-screen", "ingame", "--start-class", "1",
                         "--start-name", "Cubey", "--no-save", "--no-video"], stdout=log, stderr=log)
fails = 0
try:
    for _ in range(120):
        try:
            if "screen=ingame" in cmd("state"):
                break
        except OSError:
            pass
        time.sleep(0.5)
    before = cmd("state")
    cases = [("gcr", "gfr"), ("gfr", "gsr"), ("gsr", "glr"), ("gcb", "gfb"), ("gcv", "gfv"), ("skc", "skf"), ("r01", "r02"), ("r05", "r06")]
    for src, want in cases:
        h = with_code(GFR, src)
        reply = cmd(f"cube make owned=1 {h} {h} {h}")
        ok = " det=1 n=1 " in reply and f" code={want} q=2 " in reply
        fails += not ok
        print(("PASS" if ok else "FAIL"), src, "->", want, "|", reply.splitlines()[0])
    for args, want in [(f"owned=0 {with_code(GFR, 'gcr')}", "err nocube"), (f"owned=1 {with_code(GFR, 'gcr')}", "err norecipe")]:
        reply = cmd("cube make " + args)
        ok = reply.startswith(want)
        fails += not ok
        print(("PASS" if ok else "FAIL"), args[:8], "|", reply.strip())
    after = cmd("state")
    strip = lambda s: " ".join(t for t in s.split() if not t.startswith(("sfx=", "music", "voice=", "speech=")))
    same = strip(before) == strip(after)
    fails += not same
    print("PASS" if same else "FAIL", "state unchanged by the verb")
finally:
    proc.terminate()
    proc.wait(10)
sys.exit(1 if fails else 0)
