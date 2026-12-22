"""Regenerates the mod reference in docs/knowledge-base (data/ and events.md) from the XML and the map.
Run it from anywhere, at the end of every build that changed XML, events or the map; it takes a few seconds:
    python3 tools/kb/make_data.py        (on Windows: python tools/kb/make_data.py)
It only reads the mod files. Output is the same on Linux and Windows (UTF-8, LF)."""
import os, subprocess, sys
KB = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(KB, "..", ".."))
OUT = os.path.join(REPO, "docs", "knowledge-base")
MAP = os.path.join(REPO, "PrivateMaps", "Pacific War+.CivBeyondSwordWBSave")

def run(script, *args):
    return subprocess.run([sys.executable, "-I", "-B", "-X", "utf8", os.path.join(KB, script)] + list(args),
                          stdout=subprocess.PIPE, check=True).stdout.replace(b"\r\n", b"\n")

def write(name, data):
    path = os.path.join(OUT, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f: f.write(data)
    print("%8d  %s" % (len(data), name))

write("data/units.txt", run("tables.py", "units"))
write("data/buildings.txt", run("tables.py", "bld"))
write("data/rules-misc.txt", b"".join(b"=== " + w.encode() + b"\n" + run("tables.py", w)
      for w in ("civ", "religion", "tech", "civic", "promo", "bonus", "corp", "proj", "trait", "speed")))
write("data/settings.txt", run("settings.py"))
write("data/event-triggers.txt", run("trig.py"))
write("data/map.txt", run("map.py", MAP))
write("events.md", run("pedia_events.py"))
try:
    head = subprocess.run(["git", "-C", REPO, "log", "-1", "--format=%h, %ad", "--date=short", "--", "Assets", "PrivateMaps"],
                          stdout=subprocess.PIPE, check=True).stdout.decode().strip()
    write("data/GENERATED.txt", ("Generated from the mod files as of commit %s.\n" % head).encode())
except Exception as e:
    print("no git, GENERATED.txt not updated:", e)
