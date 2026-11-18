#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""inv_pic (d2s Item::picture) on a headless d2d. Usage: item_pic_d2d.py <path-to-d2d>.
Covers: inv_pic exists in `ground full`, `item full` and `dump items` (only with --item-verbs / --vault-verbs); rolled jewels
give inv_pic in 0..5 (several values over many rolls), rings 0..4, charms 0..2; a non-variant item (short sword) has -1;
the carried copy and `dump items` agree with the floor. Prints the example lines for the record. Skips without MPQs."""
import json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
d2d = sys.argv[1]
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "vault_verbs_d2d.py")).read()
head = src.split("VERBS = [")[0].replace("d2d = sys.argv[1]", "")
exec(compile(head, "vault_head", "exec"))
failures = []
def check(cond, what):
    if not cond:
        failures.append(what); print("FAIL:", what)
def pic(text):
    m = re.search(r"inv_pic=(-?\d+)", text)
    return int(m.group(1)) if m else None

s = Session(["--item-verbs"], name="Ip", cls=3)
j = json.loads(s.cmd("dump items").split("\n")[0])
check(all("inv_pic" in it for it in j["items"]), "dump items carries inv_pic with --item-verbs")
s.close()

s = Session(["--lab-verbs", "--vault-verbs"], name="Ip", cls=3)
seen = {"jew": set(), "rin": set(), "cm1": set()}
example = None
for code, q, n in (("jew", 4, 24), ("jew", 6, 12), ("rin", 6, 12), ("cm1", 4, 12), ("sbw", 2, 1)):
    for _ in range(n):
        gid = give(s, code, q)
        check(gid is not None, f"give {code}")
        if gid is None: continue
        text = s.cmd(f"ground full {gid}")
        p = pic(text)
        check(p is not None, f"ground full {code} carries inv_pic")
        if p is None: continue
        if code == "sbw":
            check(p == -1, f"non-variant item has inv_pic -1: {p}")
        else:
            seen[code].add(p)
        if example is None and code == "jew":
            example = text.strip().split("\n")[-1][-120:]
            nid, r = create(s, full(text)[gid], "inv")
            if nid is not None:
                check(pic(s.cmd(f"item full {nid}")) == p, "carried copy agrees with the floor")
                d = json.loads(s.cmd("dump items").split("\n")[0])
                row = [it for it in d["items"] if it["id"] == nid]
                check(row and row[0].get("inv_pic") == p, "dump items agrees")
                print("DUMP", json.dumps(row[0]) if row else None)
check(seen["jew"] and seen["jew"] <= set(range(6)) and len(seen["jew"]) >= 3, f"jewel pics within 0..5, several values: {sorted(seen['jew'])}")
check(seen["rin"] and seen["rin"] <= set(range(5)), f"ring pics within 0..4: {sorted(seen['rin'])}")
check(seen["cm1"] and seen["cm1"] <= set(range(3)), f"charm pics within 0..2: {sorted(seen['cm1'])}")
print("TABLE", {k: sorted(v) for k, v in seen.items()}); print("LINE", example)
s.close()
if failures: print(len(failures), "failure(s)"); sys.exit(1)
print("item_pic_d2d: ok")
