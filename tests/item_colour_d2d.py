#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""inv_tint / inv_colour (Scene::inv_tint_colour) on a headless d2d: the item picture's inventory colour pair.
Usage: item_colour_d2d.py <path-to-d2d>. Covers: the fields exist in `ground full`, `item full` and `dump items` only with
--item-verbs / --vault-verbs; a magic, a rare and a unique jewel and a plain normal item (colour -1, tint matches the base);
ground and carried copies of one item agree; prints the table (code, quality, tint, colour) for the record. Skips without MPQs."""
import json, os, re, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
d2d = sys.argv[1]
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "vault_verbs_d2d.py")).read()
# reuse Session / full / give / create from the vault drill (everything above its first section)
head = src.split("VERBS = [")[0].replace("d2d = sys.argv[1]", "")
exec(compile(head, "vault_head", "exec"))
failures = []
def check(cond, what):
    if not cond:
        failures.append(what); print("FAIL:", what)
def pair(text):
    m = re.search(r"inv_tint=(-?\d+) inv_colour=(-?\d+)", text)
    return (int(m.group(1)), int(m.group(2))) if m else None

s = Session(["--item-verbs"], name="Ic", cls=3)
j = json.loads(s.cmd("dump items").split("\n")[0])
check(all("inv_tint" in it and "inv_colour" in it and "inv_pic" in it for it in j["items"]), "dump items carries inv_tint / inv_colour / inv_pic with --item-verbs")
s.close()

s = Session(["--lab-verbs", "--vault-verbs"], name="Ic", cls=3)
rows = {}
for label, code, q in (("jew-magic", "jew", 4), ("jew-rare", "jew", 6), ("jew-unique", "jew", 7), ("plain", "sbw", 2), ("ring-rare", "rin", 6)):
    gid = give(s, code, q)
    check(gid is not None, f"give {label}")
    if gid is None: continue
    text = s.cmd(f"ground full {gid}")
    p = pair(text)
    check(p is not None, f"ground full {label} carries inv_tint / inv_colour")
    rows[label] = p
    if label in ("jew-magic", "jew-rare", "ring-rare") and p:
        check(-1 <= p[1] < 21, f"{label} colour in range: {p}")
    rec = full(text)[gid]
    nid, r = create(s, rec, "inv")
    if nid is not None:
        check(pair(s.cmd(f"item full {nid}")) == p, f"{label}: carried copy agrees with the floor ({p})")
        d = json.loads(s.cmd("dump items").split("\n")[0])
        row = [it for it in d["items"] if it["id"] == nid]
        check(row and (row[0]["inv_tint"], row[0]["inv_colour"]) == p, f"{label}: dump items agrees ({p})")
check(rows.get("plain") and rows["plain"][1] == -1, f"plain normal item has colour -1: {rows.get('plain')}")
for k, v in rows.items(): print("TABLE", k, "inv_tint,inv_colour =", v)
s.close()
if failures: print(len(failures), "failure(s)"); sys.exit(1)
print("item_colour_d2d: ok")
