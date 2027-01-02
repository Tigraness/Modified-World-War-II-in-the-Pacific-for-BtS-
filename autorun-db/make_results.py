"""Rebuilds the numbers table in RESULTS.md from games.csv (the part between the two TABLE markers).
Run it after adding games:   python3 -I make_results.py   (Windows: python -I make_results.py)
Only games of build 27 or later that reached turn 42 count: older rows have free text or no city turns.
The notes around the table are written by hand."""
import csv, os, re, statistics
HERE = os.path.dirname(os.path.abspath(__file__))
MIDWAY_TURN = 42
OWN = [("Japan", "J"), ("JP", "J"), ("US", "A"), ("America", "A"), ("CW", "A"), ("Commonwealth", "A"), ("Dutch", "A"),
       ("Netherlands", "A"), ("KMT", "A"), ("China", "A"), ("USSR", "A")]

def history(cell):
    """[(turn, 'J' or 'A')] of a city from texts like 'Japan T38 (US T70; Japan T92)'; None if not recorded."""
    cell = cell.strip()
    if not cell or cell[0] == "?": return None
    if re.match(r"(US|CW|Dutch|Netherlands|KMT)\b.* all (game|run)|not captured", cell): return []
    out = [(int(t), dict(OWN)[o]) for o, t in re.findall(r"\b(" + "|".join(o for o, _ in OWN) + r")(?: back)? T(\d+)", cell)]
    return sorted(out, key=lambda x: x[0]) or None

def owner_at(h, turn):
    last = "A"
    for t, o in h:
        if t <= turn: last = o
    return last

def group(r):
    run = r["run"]
    if "Midway test" in run: return "Midway tests (to T42)"
    if "Philippines test" in run: return "Philippines test (to T94)"
    if "Guadalcanal test batch 3" in run: return "Guadalcanal tests, airlifted troops (to T51)"
    if "Guadalcanal test batch 2" in run: return "Guadalcanal tests, second US force (to T51)"
    if "Guadalcanal test" in run: return "Guadalcanal tests (to T51)"
    if "Truk rally" in run: return "Truk rally tests (to T42)"
    if "Myitkyina test" in run: return "Myitkyina test (T62 to T114)"
    return "games"

def main():
    groups = {}
    for r in csv.DictReader(open(os.path.join(HERE, "games.csv"), encoding="utf-8")):
        m = re.match(r"\d+", r["build"])
        if not m or int(m.group()) < 27 or not r["end_turn"].isdigit() or int(r["end_turn"]) < MIDWAY_TURN: continue
        groups.setdefault((int(m.group()), group(r)), []).append(r)
    L = ["| Build | Games | Japan holds Midway at T42 | Singapore to Japan (turns) | Manila to Japan | Batavia to Japan | Guadalcanal back to the Allies | Wins |",
         "|---|---|---|---|---|---|---|---|"]
    for (b, g), rows in sorted(groups.items(), key=lambda x: (x[0][0], x[0][1] != "games", x[0][1])):
        def col(name): return [h for h in (history(r[name]) for r in rows) if h is not None]
        def took(name):
            hs = col(name); ts = sorted(min(t for t, o in h if o == "J") for h in hs if any(o == "J" for _, o in h))
            return hs, ts
        mid = col("midway")
        s_mid = "%d of %d" % (sum(owner_at(h, MIDWAY_TURN) == "J" for h in mid), len(mid)) if mid else "?"
        hs, ts = took("singapore")
        s_sin = "%d of %d%s" % (len(ts), len(hs), " (%s)" % ", ".join("T%d" % t for t in ts) if ts else "") if hs else "?"
        cells = []
        for n in ("manila", "batavia"):
            hs, ts = took(n); cells.append("%d of %d%s" % (len(ts), len(hs), ", median T%d" % statistics.median(ts) if ts else "") if hs else "?")
        gu = col("guadalcanal")
        n = sum(any(o == "A" and any(t2 <= t and o2 == "J" for t2, o2 in h) for t, o in h) or (bool(h) and all(o == "A" for _, o in h)) for h in gu)
        s_gu = "%d of %d" % (n, len(gu)) if gu and (g == "games" or g.startswith(("Guadalcanal", "Philippines"))) else "?" if not gu else "too short"
        wins = []
        for r in rows:
            k = re.search(r"(Allies|Allied|Japan|Axis) (DOMINATION|time|conquest)( victory| T\d+)", r["result"], re.I)  # "Allied conquest T190" too (builds 33-34)
            if k: wins.append("%s T%s%s" % (k.group(1).replace("Allied", "Allies"), (re.search(r" T(\d+)", r["result"]) or [0, r["end_turn"]])[1], (" (America sued for peace)" if k.group(1) == "Japan" else " (surrender)") if k.group(2).upper() == "DOMINATION" else " (" + k.group(2).lower() + ")"))
        L.append("| %d %s | %d | %s | %s | %s | %s | %s | %s |" % (b, g if g != "games" else "", len(rows), s_mid, s_sin, cells[0], cells[1], s_gu, ", ".join(wins) or "none"))
    table = "\n".join(L)
    p = os.path.join(HERE, "RESULTS.md")
    if os.path.exists(p):
        s = open(p, encoding="utf-8", newline="").read().replace("\r\n", "\n")
        a, z = "<!-- TABLE START -->", "<!-- TABLE END -->"
        s = s[:s.index(a) + len(a)] + "\n" + table + "\n" + s[s.index(z):]
        open(p, "w", encoding="utf-8", newline="\n").write(s)
    print(table)
main()
