#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""`debug paygold <amount> <orderid>` (apps/d2d/devctl/debug_hero.cpp; d2d --vault-pay; private fork only, ADR 0029 of the bot repo).
Covers: refused without --vault-pay (also with --lab-verbs alone), pays from the stash, refuses overdraft and non-positive and
junk amounts, an idempotent repeat of an order id (paid 0, already true, stash unchanged), the purse and every other part of
the state digest unchanged (`dump player stats items`: only the stash gold line differs), a measured run (--lockstep, or the
environment names a run) refuses, `caps` lists vault.paygold only with the flag. Usage: paygold_d2d.py <path-to-d2d>. Skips without MPQs."""
import json, os, re, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)
failures = 0


def check(cond, what):
    global failures
    print(("ok   " if cond else "FAIL ") + what)
    failures += 0 if cond else 1


class Session:
    def __init__(self, extra, env=None):
        self.home = tempfile.mkdtemp(prefix="d2d_paygold_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"), exist_ok=True)
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_paygold_{os.getpid()}_{time.time_ns()}.sock")
        e = dict(os.environ, HOME=self.home)
        e.pop("D2BOT_RUN", None); e.pop("D2D_MEASURED_RUN", None)
        e.update(env or {})
        self.proc = subprocess.Popen([d2d, "--headless", "--no-save", "--seed", "5", "--data", data, "--devctl", self.sock,
                                      "--start-screen", "ingame", "--start-class", "1", "--start-name", "Pg"] + extra,
                                     env=e, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(900):
            if os.path.exists(self.sock):
                break
            assert self.proc.poll() is None, "d2d exited during startup"
            time.sleep(0.1)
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

    def pay(self, amount, order):
        r = self.cmd(f"debug paygold {amount} {order}")
        return json.loads(r.split("\n")[0]) if r.startswith("{") else r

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


def digest(s):
    return s.cmd("dump player stats items").split("\n")


def settle(s):
    """Wait for one World tick after the last write. The write verbs change the World's character; `dump` and `state` read the
    client's copy, which a View brings only after a tick (ClientSession::publish, 40 ms), while the channel is pumped every frame.
    `debug minions` reports the World's own tick, and a later pump seeing it advance had a tick and its publish in between."""
    tick = lambda: json.loads(s.cmd("debug minions").split("\n")[0])["tick"]
    t0 = tick()
    deadline = time.time() + 20
    while tick() <= t0:
        assert time.time() < deadline, "the World did not tick"
        time.sleep(0.01)


def gold_state(s):
    return re.search(r" gold=(\d+)", s.cmd("state")).group(1)


# 1. no flag, and --lab-verbs alone: refused, caps silent
for extra in ([], ["--lab-verbs"]):
    s = Session(extra)
    try:
        r = s.cmd("debug paygold 10 o1")
        check(r.startswith("err vault pay off"), f"refused without --vault-pay {extra}: {r.strip()[:60]}")
        check("vault.paygold" not in s.cmd("caps"), f"caps does not list vault.paygold {extra}")
    finally:
        s.close()

# 2. the flag: pay, partial limits, repeat, digest
s = Session(["--vault-pay", "--lab-verbs"])
try:
    check("vault.paygold" in s.cmd("caps"), "caps lists vault.paygold with the flag")
    s.cmd("debug stat 14 777"); s.cmd("debug stat 15 7200"); settle(s)
    before = digest(s); purse = gold_state(s)
    check(purse == "777", "purse is 777 before: " + purse)
    r = s.pay(5800, "order-1"); settle(s)
    check(isinstance(r, dict) and r["ok"] and r["paid"] == 5800 and r["stash_before"] == 7200 and r["stash_after"] == 1400 and r["order"] == "order-1", f"pays 5800 from 7200: {r}")
    after = digest(s)
    diff = [(a, b) for a, b in zip(before, after) if a != b]
    check(len(before) == len(after) and 1 <= len(diff) <= 2, f"digest differs in {len(diff)} line(s) only: {diff[:2]}")
    check(all("7200" in a and "1400" in b for a, b in diff), "the differing line carries only the stash gold 7200 -> 1400")
    check(gold_state(s) == "777", "purse unchanged")
    r = s.pay(5800, "order-1"); settle(s)
    check(isinstance(r, dict) and r["paid"] == 0 and r["already"] is True and r["stash_after"] == 1400, f"repeat of order-1 pays 0, already: {r}")
    check(digest(s) == after, "repeat leaves the digest as it was")
    r = s.pay(1401, "order-2")
    check(isinstance(r, str) and r.startswith("err stash"), f"overdraft refused: {str(r).strip()[:50]}")
    for bad in ("0", "-5", "abc", "12x", "1.5"):
        r = s.pay(bad, "order-3")
        check(isinstance(r, str) and r.startswith("err amount"), f"amount {bad!r} refused")
    check(s.cmd("debug paygold 5").startswith("err debug paygold"), "missing order id: usage")
    check(s.cmd("debug paygold 5 bad/id").startswith("err order id"), "bad order id refused")
    settle(s)
    check(digest(s) == after, "refusals leave the digest as it was")
    r = s.pay(1400, "order-4")
    check(isinstance(r, dict) and r["stash_after"] == 0, "pays the whole stash exactly")
    r = s.pay(1, "order-5")
    check(isinstance(r, str) and r.startswith("err stash"), "empty stash: refused")
finally:
    s.close()

# 3. a measured run refuses
for extra, env in ((["--vault-pay", "--lockstep"], {}), (["--vault-pay"], {"D2BOT_RUN": "g2x"}), (["--vault-pay"], {"D2D_MEASURED_RUN": "1"})):
    s = Session(extra + ["--lab-verbs"], env)
    try:
        s.cmd("debug stat 15 500")
        r = s.cmd("debug paygold 100 m1")
        check(r.startswith("err measured run"), f"measured run {extra[1:] or env} refuses: {r.strip()[:50]}")
        if "--lockstep" not in extra:   # lockstep applies a stat write only at the next step
            settle(s)
            check('"stash_gold":500' in "\n".join(digest(s)), "stash unchanged in a measured run")
    finally:
        s.close()
sys.exit(1 if failures else 0)
