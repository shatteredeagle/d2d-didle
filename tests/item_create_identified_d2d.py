#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""item create identified=0|1 (vault verbs, fork only); session helpers copied from vault_verbs_d2d.py. Vault verbs (apps/d2d/devctl/vault_verbs.hpp), end to end on a headless d2d. Usage: vault_verbs_d2d.py <path-to-d2d>.
Covers: default create keeps the record flag, identified=1 creates identified with the affixes visible, identified=0, a bad value. Skips without MPQs."""
import os, re, shutil, socket, subprocess, sys, tempfile, time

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


def full(text):
    rows = {}
    for m in re.finditer(r"^#(-?\d+) raw=(\w+) norm=(\w+) (.*)$", text, re.M):
        rows[int(m.group(1))] = dict(raw=m.group(2), norm=m.group(3), view=m.group(4))
    return rows


def give(s, code, q=2, extra=""):
    r = s.cmd(f"debug give {code} {q} {extra}".strip())
    m = re.match(r"ok #(\d+)", r)
    return int(m.group(1)) if m else None


def capture(s, gid):
    return full(s.cmd(f"ground full {gid}"))[gid]


def create(s, rec, where="stash", key=None):
    r = s.cmd(f"item create {rec['norm']} {where}" + (f" key={key}" if key else ""))
    m = re.match(r"create id=(\d+) at=(\d+),(\d+)", r)
    return (int(m.group(1)) if m else None), r.strip()



failures = []


def check(cond, what):
    if not cond:
        failures.append(what)
        print("FAIL:", what)


def ident(text, nid):
    m = re.search(rf"^#{nid} .*? id'd=(\d)", text, re.M)
    return int(m.group(1)) if m else None


s = Session(["--lab-verbs", "--vault-verbs"], name="Ic", cls=3)
for code, quality in (("lsd", 4), ("lsd", 6)):   # magic, rare
    gid = give(s, code, quality, "unid")
    check(gid is not None, f"give an unidentified quality {quality} {code}")
    rec = capture(s, gid)
    check(ident(s.cmd(f"ground full {gid}"), gid) == 0, "the floor copy is unidentified")
    # default path unchanged: the record's own flag (unidentified) stands
    nid, reply = create(s, rec, "stash")
    check(nid is not None and ident(s.cmd("item full"), nid) == 0, f"default create keeps it unidentified (q{quality}): {reply}")
    # identified=1: created identified, affixes in the same line
    r = s.cmd(f"item create {rec['norm']} stash identified=1")
    m = re.match(r"create id=(\d+)", r)
    check(bool(m), f"identified=1 creates: {r.strip()}")
    if m:
        nid2 = int(m.group(1))
        line = full(s.cmd("item full")).get(nid2, {}).get("view", "")
        check(ident(s.cmd("item full"), nid2) == 1, f"identified=1 item is identified (q{quality})")
        check(re.search(r"aff=\S*[1-9]", line) or re.search(r"nprops=[1-9]", line) or re.search(r"pre=[1-9]|suf=[1-9]|rare=[1-9]", line), f"affixes visible on the identified item: {line[:160]}")
        dump = s.cmd("dump items")
        check(f'"id":{nid2},' in dump, "dump items lists the identified item")
    # identified=0 on an identified record, and a bad value
    r0 = s.cmd(f"item create {rec['norm']} stash identified=0")
    check(r0.startswith("create"), f"identified=0 creates: {r0.strip()}")
check(s.cmd("item create 4a4d identified=2").startswith("err parse"), "a bad identified value is err parse")
s.close()
if failures:
    print("FAILURES:", len(failures))
    sys.exit(1)
print("OK", len(failures))
