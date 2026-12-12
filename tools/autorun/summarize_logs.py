"""Summarise the logs of a WWII in the Pacific+ game run (read-only).

Usage:  py -3 -I summarize_logs.py <Logs folder> [<output .md file>]

Reads the mod's own logs (WW2_Production.log, WW2_IdleStacks.log, WW2_Transports.log) and the
game's PythonDbg.log / PythonErr.log, and prints a Markdown report: what each nation built, stacks
that sat idle, transports that sailed empty, losses and kills, cities taken, nations eliminated,
and any Python errors. Missing logs are skipped. Nothing is written except the optional output file.
"""

import collections
import os
import re
import sys

TOP = 8            # items shown per nation in the production table
IDLE_TURNS = 5     # a stack seen idle on this many turns or more is listed
EMPTY_TURNS = 5    # a transport seen empty on this many turns or more is listed

RE_KILL = re.compile(r"^PY:Player (\d+) Civilization (.+?) Unit (.+?) was killed by Player (\d+)")
RE_ALIVE = re.compile(r"^PY:Player (\d+)'s alive status set to: (\d+)")
RE_ACQUIRED = re.compile(r"^PY:City Acquired and Kept Event: (.+)")
RE_BUILD = re.compile(r"turn (\d+) player (\d+) city (.+?) builds (.+?) \|")
RE_IDLE = re.compile(r"turn (\d+) player (\d+) city (.+?) units (\d+) .*?target (\S+) .*?\| did (\w+)")
RE_TRANSPORT = re.compile(r"turn (\d+) transport (\d+) (.+?) at (-?\d+),(-?\d+) \((.*?)\) cargo (\d+) of (\d+)")


def scenario_names():
    """Player number -> nation name (CivDesc), from the mod's scenario map in PrivateMaps.

    The map lists its players in order, one BeginPlayer block each, so the n-th block is player n.
    Used so every nation has a name, not only those PythonDbg.log names because they lost a unit.
    """
    names = {"18": "Barbarians"}
    maps = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "PrivateMaps")
    try:
        files = sorted(f for f in os.listdir(maps) if f.endswith(".CivBeyondSwordWBSave"))
    except OSError:
        return names
    if not files:
        return names
    player = -1
    with open(os.path.join(maps, files[0]), encoding="latin-1") as f:
        for line in f:
            line = line.strip()
            if line == "BeginPlayer":
                player += 1
            elif line.startswith("CivDesc=") and player >= 0:
                names[str(player)] = line[len("CivDesc="):]
    return names


def read_lines(folder, name):
    path = os.path.join(folder, name)
    if not os.path.isfile(path):
        return None
    with open(path, encoding="latin-1") as f:
        return f.read().splitlines()


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    folder = sys.argv[1]
    out = []
    w = out.append

    names = scenario_names()  # player number -> nation name; PythonDbg.log can correct it below

    def who(p):
        return "%s (%s)" % (names.get(p, "player"), p) if p in names else "player %s" % p

    dbg = read_lines(folder, "PythonDbg.log") or []
    losses = collections.Counter()
    kills = collections.Counter()
    lost_types = collections.defaultdict(collections.Counter)
    acquired = []
    dead = []
    for line in dbg:
        m = RE_KILL.match(line)
        if m:
            loser, civ, unit, killer = m.group(1), m.group(2), m.group(3), m.group(4)
            names[loser] = civ
            losses[loser] += 1
            kills[killer] += 1
            lost_types[loser][unit] += 1
            continue
        m = RE_ALIVE.match(line)
        if m and m.group(2) == "0":
            dead.append(m.group(1))
            continue
        m = RE_ACQUIRED.match(line)
        if m:
            acquired.append(m.group(1).strip())

    prod = read_lines(folder, "WW2_Production.log")
    idle = read_lines(folder, "WW2_IdleStacks.log")
    trans = read_lines(folder, "WW2_Transports.log")

    turns = set()
    builds = collections.defaultdict(collections.Counter)
    for line in prod or []:
        m = RE_BUILD.search(line)
        if m:
            turns.add(int(m.group(1)))
            builds[m.group(2)][m.group(4).strip()] += 1

    w("# Run summary: %s" % os.path.abspath(folder))
    w("")
    if turns:
        w("Turns in the production log: %d to %d." % (min(turns), max(turns)))
        w("")

    # Python errors first: they matter most
    err = read_lines(folder, "PythonErr.log")
    w("## Python errors")
    if err is None:
        w("PythonErr.log not found.")
    elif not any(l.strip() for l in err):
        w("None (PythonErr.log is empty).")
    else:
        w("PythonErr.log has %d lines. First 40:" % len(err))
        w("```")
        out.extend(err[:40])
        w("```")
    w("")

    w("## Losses and kills (PythonDbg.log)")
    if not losses and not kills:
        w("No unit losses logged.")
    else:
        w("| Nation | Units lost | Units killed | Most lost |")
        w("|---|---:|---:|---|")
        for p in sorted(set(losses) | set(kills), key=lambda x: int(x)):
            top = ", ".join("%s %d" % (u, n) for u, n in lost_types[p].most_common(3))
            w("| %s | %d | %d | %s |" % (who(p), losses[p], kills[p], top))
    w("")
    if acquired:
        w("Cities taken and kept (%d): %s." % (len(acquired), ", ".join(acquired)))
        w("")
    if dead:
        w("Nations eliminated: %s." % ", ".join(who(p) for p in dead))
        w("")

    w("## Production (WW2_Production.log)")
    if prod is None:
        w("WW2_Production.log not found.")
    elif not builds:
        w("No production choices logged.")
    else:
        for p in sorted(builds, key=lambda x: int(x)):
            total = sum(builds[p].values())
            top = ", ".join("%s %d" % (b, n) for b, n in builds[p].most_common(TOP))
            w("- **%s**: %d choices. %s" % (who(p), total, top))
    w("")

    w("## Idle stacks (WW2_IdleStacks.log)")
    if idle is None:
        w("WW2_IdleStacks.log not found.")
    else:
        stacks = {}
        for line in idle:
            m = RE_IDLE.search(line)
            if not m:
                continue
            key = (m.group(2), m.group(3))
            s = stacks.setdefault(key, {"turns": set(), "max": 0, "first": None, "last": None,
                                        "did": collections.Counter(), "target": collections.Counter()})
            t = int(m.group(1))
            s["turns"].add(t)
            s["max"] = max(s["max"], int(m.group(4)))
            s["first"] = t if s["first"] is None else min(s["first"], t)
            s["last"] = t if s["last"] is None else max(s["last"], t)
            s["did"][m.group(6)] += 1
            s["target"][m.group(5)] += 1
        listed = [(k, s) for k, s in stacks.items() if len(s["turns"]) >= IDLE_TURNS]
        if not listed:
            w("No stack was logged on %d or more turns." % IDLE_TURNS)
        else:
            w("Stacks logged on %d or more turns:" % IDLE_TURNS)
            w("")
            w("| Nation | City | Turns logged | First-last | Most units | Did | Target |")
            w("|---|---|---:|---|---:|---|---|")
            for (p, city), s in sorted(listed, key=lambda x: -len(x[1]["turns"])):
                did = ", ".join("%s %d" % kv for kv in s["did"].most_common())
                tgt = ", ".join("%s %d" % kv for kv in s["target"].most_common(2))
                w("| %s | %s | %d | %d-%d | %d | %s | %s |" % (who(p), city, len(s["turns"]),
                  s["first"], s["last"], s["max"], did, tgt))
    w("")

    w("## Transports (WW2_Transports.log)")
    if trans is None:
        w("WW2_Transports.log not found.")
    else:
        empty_turns = collections.defaultdict(set)
        seen = {}
        n_empty = n_loaded = 0
        for line in trans:
            m = RE_TRANSPORT.search(line)
            if not m:
                continue
            tid, name, cargo = m.group(2), m.group(3), int(m.group(7))
            seen[tid] = name
            if cargo == 0:
                n_empty += 1
                empty_turns[tid].add(int(m.group(1)))
            else:
                n_loaded += 1
        w("%d transports logged; %d lines with cargo, %d empty." % (len(seen), n_loaded, n_empty))
        listed = [(tid, ts) for tid, ts in empty_turns.items() if len(ts) >= EMPTY_TURNS]
        if listed:
            w("")
            w("Empty on %d or more turns:" % EMPTY_TURNS)
            w("")
            for tid, ts in sorted(listed, key=lambda x: -len(x[1]))[:20]:
                w("- %s (id %s): empty on %d turns, %d-%d" % (seen[tid], tid, len(ts), min(ts), max(ts)))
    w("")

    text = "\n".join(out)
    if len(sys.argv) > 2:
        with open(sys.argv[2], "w", encoding="utf-8", newline="\r\n") as f:
            f.write(text + "\n")
    sys.stdout.write(text + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
