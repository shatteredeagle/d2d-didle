#!/usr/bin/env python3
"""d.idle fork: collect d2d and the dylibs it needs into one relocatable folder.

  macos_bundle.py <d2d binary> <out dir>

out/d2d, out/lib/*.dylib. Every dependency outside /usr/lib and /System is
copied (symlinks resolved), given an @executable_path / @loader_path install
name, and the whole folder is re-signed ad hoc (arm64 needs a signature after
install_name_tool). Fails when a dependency can't be found or when anything in
the result still points outside the folder or the system. Runs on macOS only
(otool, install_name_tool, codesign). The Qt launcher is not part of this.
"""
import os, shutil, subprocess, sys

SYSTEM = ("/usr/lib/", "/System/Library/")

def sh(*a):
    return subprocess.run(a, check=True, capture_output=True, text=True).stdout

def deps(path):
    out = sh("otool", "-L", path).splitlines()[1:]
    return [l.strip().split(" (")[0] for l in out if l.strip()]

def rpaths(path):
    lines = sh("otool", "-l", path).splitlines()
    res = []
    for i, l in enumerate(lines):
        if l.strip() == "cmd LC_RPATH":
            res.append(lines[i + 2].strip().split(" (")[0].split(None, 1)[1])
    return res

def resolve(dep, origin, extra):
    """Absolute real path of a dependency, or None."""
    d = os.path.dirname(origin)
    if dep.startswith("@loader_path/") or dep.startswith("@executable_path/"):
        c = os.path.join(d, dep.split("/", 1)[1])
        return os.path.realpath(c) if os.path.exists(c) else None
    if dep.startswith("@rpath/"):
        name = dep[len("@rpath/"):]
        cands = []
        for r in rpaths(origin):
            r = r.replace("@loader_path", d).replace("@executable_path", d)
            cands.append(os.path.join(r, name))
        cands += [os.path.join(x, name) for x in extra]
        for c in cands:
            if os.path.exists(c):
                return os.path.realpath(c)
        return None
    if dep.startswith("/") and os.path.exists(dep):
        return os.path.realpath(dep)
    return None

def main():
    binary, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    brew = sh("brew", "--prefix").strip()
    extra = [brew + "/lib"] + [os.path.join(brew, "opt", p, "lib") for p in os.listdir(brew + "/opt")]
    lib = os.path.join(out, "lib")
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(lib)
    shutil.copy2(binary, os.path.join(out, "d2d"))
    todo = [(binary, os.path.join(out, "d2d"))]   # (original, copy)
    done = {}                                      # real path -> copy path
    changes = {}                                   # copy path -> [(old, name)]
    while todo:
        orig, copy = todo.pop()
        os.chmod(copy, 0o755)
        for dep in deps(orig):
            if dep.startswith(SYSTEM):
                continue
            real = resolve(dep, orig, extra)
            if real is None:
                sys.exit("cannot find %s (needed by %s)" % (dep, orig))
            if real.startswith(SYSTEM):
                continue
            name = os.path.basename(real)
            dest = os.path.join(lib, name)
            if real not in done:
                shutil.copy2(real, dest)
                done[real] = dest
                todo.append((real, dest))
            changes.setdefault(copy, []).append((dep, os.path.basename(done[real])))
    for copy, lst in changes.items():
        prefix = "@executable_path/lib/" if copy == os.path.join(out, "d2d") else "@loader_path/"
        for old, name in lst:
            subprocess.run(["install_name_tool", "-change", old, prefix + name, copy], check=True)
    for dest in done.values():
        subprocess.run(["install_name_tool", "-id", "@loader_path/" + os.path.basename(dest), dest], check=True)
        # Homebrew rpaths point into /opt/homebrew; nothing is looked up by rpath now.
        for r in rpaths(dest):
            subprocess.run(["install_name_tool", "-delete_rpath", r, dest], check=True)
    for r in rpaths(os.path.join(out, "d2d")):
        subprocess.run(["install_name_tool", "-delete_rpath", r, os.path.join(out, "d2d")], check=True)
    files = [os.path.join(out, "d2d")] + sorted(done.values())
    for f in files:
        subprocess.run(["codesign", "--force", "--sign", "-", f], check=True)
    bad = 0
    for f in files:
        print("==", os.path.relpath(f, out), os.path.getsize(f), "bytes")
        for dep in deps(f)[1:] if f.endswith(".dylib") else deps(f):
            print("   ", dep)
            ok = dep.startswith(SYSTEM) or dep.startswith("@executable_path/lib/") or dep.startswith("@loader_path/")
            if not ok:
                bad += 1
                print("    ^ NOT RELOCATABLE")
    if bad:
        sys.exit("%d dependencies outside the folder and the system" % bad)

main()
