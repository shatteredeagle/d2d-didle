#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""`debug creditgold <amount> <orderid>` (apps/d2d/devctl/debug_hero.cpp; d2d --vault-pay; private fork only, ADR 0029 of the bot repo, vault sale amendment).
Covers: refused without --vault-pay (also with --lab-verbs alone), adds to the stash exactly, refuses an amount past the stash limit (2,500,000: nothing changes, the answer names the room) and non-positive and
junk amounts, an idempotent repeat of an order id (credited 0, already true, stash unchanged), the purse and every other part of
the state digest unchanged (`dump player stats items`: only the stash gold line differs; a paygold after a creditgold takes it back), a measured run (--lockstep, or the
environment names a run) refuses, `caps` lists vault.creditgold only with the flag. Usage: creditgold_d2d.py <path-to-d2d>. Skips without MPQs."""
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
        self.home = tempfile.mkdtemp(prefix="d2d_creditgold_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"), exist_ok=True)
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_creditgold_{os.getpid()}_{time.time_ns()}.sock")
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

    def pay(self, amount, order, verb="creditgold"):
        r = self.cmd(f"debug {verb} {amount} {order}")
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


def settled(s, stash):
    """The dump reads the world's copy of the stats, which follows the session's at a tick: wait until it shows the stash gold."""
    for _ in range(50):
        d = digest(s)
        if f'"stash_gold":{stash}' in "\n".join(d):
            time.sleep(0.3)
            return digest(s)
        time.sleep(0.1)
    return digest(s)


def gold_state(s):
    return re.search(r" gold=(\d+)", s.cmd("state")).group(1)


# 1. no flag, and --lab-verbs alone: refused, caps silent
for extra in ([], ["--lab-verbs"]):
    s = Session(extra)
    try:
        r = s.cmd("debug creditgold 10 o1")
        check(r.startswith("err vault pay off"), f"refused without --vault-pay {extra}: {r.strip()[:60]}")
        check("vault.creditgold" not in s.cmd("caps"), f"caps does not list vault.creditgold {extra}")
    finally:
        s.close()

# 2. the flag: credit, the limit, repeat, digest
s = Session(["--vault-pay", "--lab-verbs"])
try:
    check("vault.creditgold" in s.cmd("caps"), "caps lists vault.creditgold with the flag")
    s.cmd("debug stat 14 777"); s.cmd("debug stat 15 7200")
    before = settled(s, 7200)
    check(gold_state(s) == "777", "purse is 777 before")
    r = s.pay(5800, "sale-1")
    check(isinstance(r, dict) and r["ok"] and r["credited"] == 5800 and r["stash_before"] == 7200 and r["stash_after"] == 13000 and r["room"] == 2500000 - 13000 and r["order"] == "sale-1", f"credits 5800 to 7200: {r}")
    after = settled(s, 13000)
    diff = [(a, b) for a, b in zip(before, after) if a != b]
    check(len(before) == len(after) and 1 <= len(diff) <= 2, f"digest differs in {len(diff)} line(s) only: {diff[:2]}")
    check(all("7200" in a and "13000" in b for a, b in diff), "the differing line carries only the stash gold 7200 -> 13000")
    check(gold_state(s) == "777", "purse unchanged")
    r = s.pay(5800, "sale-1")
    check(isinstance(r, dict) and r["credited"] == 0 and r["already"] is True and r["stash_after"] == 13000, f"repeat of sale-1 credits 0, already: {r}")
    check(digest(s) == after, "repeat leaves the digest as it was")
    for bad in ("0", "-5", "abc", "12x", "1.5"):
        r = s.pay(bad, "sale-3")
        check(isinstance(r, str) and r.startswith("err amount"), f"amount {bad!r} refused")
    check(s.cmd("debug creditgold 5").startswith("err debug creditgold"), "missing order id: usage")
    check(s.cmd("debug creditgold 5 bad/id").startswith("err order id"), "bad order id refused")
    check(digest(s) == after, "refusals leave the digest as it was")
    # the limit: 2,500,000 - 13,000 = 2,487,000 of room
    r = s.pay(2487001, "sale-4")
    check(isinstance(r, str) and r.startswith("err room") and "2487000" in r, f"one over the room is refused with the room: {str(r).strip()[:80]}")
    check(digest(s) == after, "the refused credit changed nothing")
    r = s.pay(3000000, "sale-5")
    check(isinstance(r, str) and r.startswith("err room"), "an amount over the whole limit is refused")
    r = s.pay(2487000, "sale-6")
    check(isinstance(r, dict) and r["stash_after"] == 2500000 and r["room"] == 0, f"fills the stash to exactly 2,500,000: {r}")
    r = s.pay(1, "sale-7")
    check(isinstance(r, str) and r.startswith("err room"), "a full stash takes nothing")
    r = s.pay(1000, "sale-6")
    check(isinstance(r, dict) and r["already"] is True, "a repeated id on a full stash is still a no-op")
    # a paygold takes some back, then a refused id stays refused-free: ids are per verb
    r = s.pay(100, "pay-1", verb="paygold")
    check(isinstance(r, dict) and r["paid"] == 100 and r["stash_after"] == 2499900, f"paygold after a credit: {r}")
finally:
    s.close()

# 3. a measured run refuses
for extra, env in ((["--vault-pay", "--lockstep"], {}), (["--vault-pay"], {"D2BOT_RUN": "g2x"}), (["--vault-pay"], {"D2D_MEASURED_RUN": "1"})):
    s = Session(extra + ["--lab-verbs"], env)
    try:
        s.cmd("debug stat 15 500")
        if "--lockstep" not in extra:
            settled(s, 500)
        r = s.cmd("debug creditgold 100 m1")
        check(r.startswith("err measured run"), f"measured run {extra[1:] or env} refuses: {r.strip()[:50]}")
        if "--lockstep" not in extra:   # lockstep applies a stat write only at the next step
            check('"stash_gold":500' in "\n".join(digest(s)), "stash unchanged in a measured run")
    finally:
        s.close()
sys.exit(1 if failures else 0)
