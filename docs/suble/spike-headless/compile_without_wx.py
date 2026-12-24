"""Compile selected sources with -fsyntax-only after removing every wxWidgets flag.

Usage: python3 -I compile_without_wx.py <build dir> <source file relative to repo root> ...
Uses build/compile_commands.json from a normal Aegisub configure. A source that fails here
includes wx headers (directly or indirectly) or needs a wx define. Prints one line per file
and the first error. Exit status is always 0: this is a report, not a gate.
"""
import json, shlex, subprocess, sys, os

build = sys.argv[1]
wanted = sys.argv[2:]
db = json.load(open(os.path.join(build, "compile_commands.json")))
by_file = {}
for e in db:
    by_file.setdefault(os.path.normpath(os.path.join(e["directory"], e["file"])), e)

def strip(argv):
    out, skip = [], False
    for i, a in enumerate(argv):
        if skip:
            skip = False
            continue
        if a == "-o" or a == "-MF" or a == "-MQ" or a == "-MT":
            skip = True
            continue
        if a in ("-MD", "-MMD") or a.startswith("-fpch") or a == "-Winvalid-pch":
            continue
        if "wx" in a.lower() or "__WX" in a:
            continue
        if a == "-c":
            continue
        out.append(a)
    return out

ok = bad = 0
for w in wanted:
    key = None
    for k in by_file:
        if k.endswith("/" + w):
            key = k
            break
    if key is None:
        print("MISSING  %s (not in compile_commands.json)" % w)
        continue
    e = by_file[key]
    argv = strip(shlex.split(e["command"]))
    argv += ["-fsyntax-only"]
    r = subprocess.run(argv, cwd=e["directory"], capture_output=True, text=True)
    if r.returncode == 0:
        ok += 1
        print("OK       %s" % w)
    else:
        bad += 1
        first = next((l for l in r.stderr.splitlines() if "error" in l), r.stderr.strip().splitlines()[0] if r.stderr.strip() else "?")
        print("FAIL     %s\n           %s" % (w, first[:220]))
print("\nsummary: %d compile without wx, %d fail" % (ok, bad))
