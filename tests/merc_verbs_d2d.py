#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Mercenary item verbs (components/game/item_verbs.hpp, apps/d2d/devctl/verbs.hpp), end to end on a headless d2d:
`caps` lists item.merc-equip / item.merc-unequip only with --item-verbs; `item merc-equip <id>` and `item merc-unequip <slot>`
end where the manual command sequence (`cmd hand`, `cmd merc 0`, `cmd grid`; `cmd hand`-less `cmd merc <slot>`, `cmd grid`) ends
(a differential: both runs start from the same seed and the same gives); equip then unequip restores the gear; refusals say
why and move nothing (no merc, wrong type, requirements, dead). Usage: merc_verbs_d2d.py <path-to-d2d>. Skips without MPQs."""
import json, os, re, socket, subprocess, sys, tempfile, time

d2d = sys.argv[1]
data = os.environ.get("D2_MPQ_DIR") or os.path.expanduser("~/Workspace/private/diablo2")
if not os.path.exists(os.path.join(data, "d2data.mpq")):
    print(f"SKIP: {data}/d2data.mpq not found")
    sys.exit(77)


class Session:
    def __init__(self, extra):
        self.home = tempfile.mkdtemp(prefix="d2d_mercverbs_")
        os.makedirs(os.path.join(self.home, ".config/d2d/save"))
        self.sock = os.path.join(tempfile.gettempdir(), f"d2d_mercverbs_{os.getpid()}_{time.time_ns()}.sock")
        self.proc = subprocess.Popen([d2d, "--headless", "--no-save", "--seed", "3", "--data", data, "--devctl", self.sock,
                                      "--start-screen", "ingame", "--start-class", "3", "--start-name", "Mv"] + extra,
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

    def items(self):
        rows = {}
        for m in re.finditer(r"\[(\w+) loc=(\d+) slot=(\d+) q=\d+ panel=(\d+) id=(-?\d+) size=\d+x\d+ at=(\d+),(\d+)\]", self.cmd("items")):
            rows[int(m.group(5))] = (m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4)), int(m.group(6)), int(m.group(7)))
        return rows

    def merc(self):
        return json.loads(self.cmd("dump merc").split("\n")[0])["merc"]

    def worn(self):
        """What the merc wears: {slot: (id, code)}."""
        return {i["slot"]: (i["id"], i["code"]) for i in self.merc().get("items", [])}

    def settle(self, want, tries=60):
        for _ in range(tries):
            try:
                if want():
                    return
            except KeyError:                       # an item is in the hand for a moment: not listed
                pass
            time.sleep(0.1)
        raise AssertionError(f"state never settled: {self.items()} {self.worn()}")

    def give(self, code):
        before = set(self.items())
        assert self.cmd(f"debug give {code} pack").startswith("ok"), code
        time.sleep(0.4)
        new = [i for i in self.items() if i not in before]
        assert len(new) == 1, new
        return new[0]

    def close(self):
        self.proc.terminate()
        self.proc.wait(10)


def pack_state(rows):
    """The pack by item code and place, not by unit id."""
    return sorted((r[0], r[1], r[2], r[3], r[4], r[5]) for r in rows.values())


def hire(session, wanted_code):
    """Hire the first type whose merc has the dump code `wanted_code` (None: the first that is not a rogue)."""
    known = [int(x) for x in re.findall(r"\d+", session.cmd("debug merc hire -1").split("known:")[1])]
    for type_id in known:
        assert session.cmd(f"debug merc hire {type_id}").startswith("ok"), type_id
        time.sleep(0.6)
        code = session.merc().get("code", "")
        if (wanted_code and code.endswith(wanted_code)) or (not wanted_code and not code.endswith("RG")):
            return type_id
    raise AssertionError(f"no hireling type with code {wanted_code}")


# 1. Without --item-verbs: no capability, the verb is refused.
off = Session([])
try:
    assert "item.merc-equip" not in off.cmd("caps"), off.cmd("caps")
    assert off.cmd("item merc-equip 1").startswith("err lab verbs off"), off.cmd("item merc-equip 1")
finally:
    off.close()

# 2. With --item-verbs: capability, refusals, then the differential against the manual sequence (a Rogue Scout).
verbs = Session(["--lab-verbs"])
manual = Session(["--lab-verbs"])
try:
    caps = verbs.cmd("caps")
    assert "item.merc-equip" in caps and "item.merc-unequip" in caps, caps
    for session in (verbs, manual):
        session.cmd("debug clearinv")
    # No merc yet.
    cap = verbs.give("cap")
    assert verbs.cmd(f"item merc-equip {cap}").startswith("err merc"), verbs.cmd(f"item merc-equip {cap}")
    assert verbs.cmd("item merc-unequip head").startswith("err merc")
    for session in (verbs, manual):
        hire(session, "RG")
        session.cmd("debug clearinv"); time.sleep(0.4)
    bow_v, cap_v, spear_v, plate_v = (verbs.give(c) for c in ("sbw", "cap", "spr", "plt"))
    bow_m, cap_m = manual.give("sbw"), manual.give("cap")
    spear_m, plate_m = manual.give("spr"), manual.give("plt")
    before = verbs.items()
    for line, why in ((f"item merc-equip {spear_v}", "err merctype"), (f"item merc-equip {plate_v}", "err requirements"),
                      ("item merc-equip 99999", "err item"), ("item merc-unequip head", "err place"), ("item merc-unequip neck", "err slot")):
        got = verbs.cmd(line)
        assert got.startswith(why), (line, got)
    time.sleep(0.3)
    assert verbs.items() == before and not verbs.worn(), "a refusal moved something"

    # Equip the cap and the bow: both land on him, where the manual sequence puts them.
    for item_v, item_m, slot, code in ((cap_v, cap_m, 1, "cap"), (bow_v, bow_m, 4, "sbw")):
        r = verbs.cmd(f"item merc-equip {item_v}")
        assert re.match(rf"merc-equip id={item_v} slot={slot} displaced=-1 at=-1,-1", r), r
        verbs.settle(lambda: verbs.worn().get(slot, (0, ""))[1] == code and item_v not in verbs.items())
        manual.cmd(f"cmd hand {item_m}"); manual.cmd("cmd merc 0")
        manual.settle(lambda: manual.worn().get(slot, (0, ""))[1] == code and item_m not in manual.items())
        assert pack_state(verbs.items()) == pack_state(manual.items())

    # Swap the cap for a second one: the old one comes back to the pack at the spot the answer names.
    cap2_v, cap2_m = verbs.give("cap"), manual.give("cap")
    r = verbs.cmd(f"item merc-equip {cap2_v}")
    m = re.match(rf"merc-equip id={cap2_v} slot=1 displaced={cap_v} at=(\d+),(\d+)", r)
    assert m, r
    verbs.settle(lambda: verbs.worn().get(1, (0, ""))[0] == cap2_v and cap_v in verbs.items())
    manual.cmd(f"cmd hand {cap2_m}"); manual.cmd("cmd merc 0"); time.sleep(0.4); manual.cmd(f"cmd grid {m.group(1)} {m.group(2)}")
    manual.settle(lambda: manual.worn().get(1, (0, ""))[0] == cap2_m and cap_m in manual.items())
    assert pack_state(verbs.items()) == pack_state(manual.items()), (verbs.items(), manual.items())

    # Take the bow off, then equip it again: the merc's gear is as it was.
    worn_before = {s: c for s, (_, c) in verbs.worn().items()}
    r = verbs.cmd("item merc-unequip rhand")
    mu = re.match(rf"merc-unequip id=\d+ slot=4 displaced={bow_v} at=(\d+),(\d+)", r)
    assert mu, r
    verbs.settle(lambda: 4 not in verbs.worn() and bow_v in verbs.items())
    manual.cmd("cmd merc 4"); time.sleep(0.4); manual.cmd(f"cmd grid {mu.group(1)} {mu.group(2)}")
    manual.settle(lambda: 4 not in manual.worn() and bow_m in manual.items())
    assert pack_state(verbs.items()) == pack_state(manual.items())
    assert verbs.cmd("item merc-unequip rhand").startswith("err place")
    assert verbs.cmd(f"item merc-equip {bow_v}").startswith("merc-equip")
    verbs.settle(lambda: verbs.worn().get(4, (0, ""))[0] == bow_v)
    assert {s: c for s, (_, c) in verbs.worn().items()} == worn_before, "equip after unequip did not restore the gear"

    # A dead merc: refused, nothing moves.
    assert verbs.cmd("debug merc kill").startswith("ok")
    time.sleep(1.5)
    snap = verbs.items()
    assert verbs.cmd("item merc-unequip head").startswith("err dead"), verbs.cmd("item merc-unequip head")
    assert verbs.cmd(f"item merc-equip {plate_v}").startswith("err dead")
    assert verbs.items() == snap

    # Another type refuses the bow (a spear carrier or a sword carrier).
    other = Session(["--lab-verbs"])
    try:
        hire(other, None)
        other.cmd("debug clearinv"); time.sleep(0.4)
        bow_o = other.give("sbw")
        got = other.cmd(f"item merc-equip {bow_o}")
        assert got.startswith("err merctype"), got
    finally:
        other.close()
    print("ok: merc verbs match the manual command sequence; refusals move nothing")
finally:
    verbs.close()
    manual.close()
