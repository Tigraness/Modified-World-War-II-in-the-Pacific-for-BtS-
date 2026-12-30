"""Summarise the logs of a WWII in the Pacific+ game run (read-only).

Usage:  py -3 -I summarize_logs.py <Logs folder> [<output .md file>]

Reads the mod's own logs (WW2_Production.log, WW2_IdleStacks.log, WW2_Transports.log, from build 21
WW2_Objectives.log and WW2_Captures.log, from build 23 WW2_AirRaids.log, from build 30 WW2_Mines.log, WW2_Paranoid.log, WW2_Fukkaku.log, WW2_Raiders.log and WW2_Research.log) and the game's PythonDbg.log (from build 23 also
each nation's economy every turn) / PythonErr.log, and prints a
Markdown report: who holds Guadalcanal and the other victory cities at the end, every city that changed
hands (with turn and date), the AI US invasion decisions, what each nation built, stacks that sat idle,
transports that sailed empty, losses and kills, gold, research and production, nations eliminated, and any Python errors. Missing logs
are skipped. Nothing is written except the optional output file.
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
RE_OBJECTIVE = re.compile(r"turn (\d+) \((.+?)\) objective (.+?) at (\d+),(\d+) owner (\d+) (.*)$")
RE_CAPTURE = re.compile(r"turn (\d+) \((.+?)\) city (.+?) at (\d+),(\d+) from (\d+) (.+?) to (\d+) (.+?) by (.*)$")
RE_DECISION = re.compile(r"turn (\d+) transport (\d+) at (-?\d+),(-?\d+) decision (.+?) \| city (.+?) \((-?\d+),(-?\d+)\) \| (.*)$")
RE_PLAN = re.compile(r"turn (\d+) plan (\d+) target (.+?) at (\d+),(\d+) owner (\d+)")
RE_TRAINED = re.compile(r"turn (\d+) player (\d+) city (.+?) trained (.+?) \| unitAI (-?\d+) \| of this type on the tile (\d+)")
RE_AIRRAID = re.compile(r"turn (\d+) player (\d+) (hangar|port) raid by (.+?) from \((-?\d+),(-?\d+)\) on (.+?) \((-?\d+),(-?\d+)\) owner (-?\d+): (intercepted|no target|destroyed|sunk|damaged|miss) (.+?) (-?\d+)%?\s*$")
RE_ECONOMY = re.compile(r"^PY:WW2 economy turn (\d+) player (\d+) (.+?) \|(.*)$")
RE_FIELD = re.compile(r"([a-z]+) (-?\d+)")
ECONOMY_STEP = 10           # turns between rows of the economy trend tables
ECONOMY_TREND = ("0", "1")  # nations that get a trend table: Japan and the United States
RE_AIRRAID_LOOSE = re.compile(r"turn\s+(\d+)\s+player\s+(\d+)\s+(hangar|port)\s+raid(?:.*?\bon\s+(.+?)\s+\()?(?:.*?:\s+(intercepted|no target|destroyed|sunk|damaged|miss)\b)?", re.I)
RE_MINE = re.compile(r'turn (\d+) (lay|sweep|hit|lucky|cost) player (\d+) (\S+): (\S+) "(.*?)" at (-?\d+),(-?\d+) waters (.+?) \| (.*)$')  # build 30
# build 30: "[ts] turn 45 | Komet (Hilfskreuzer) | player 0 Japan | at 12,57 | sank ..." and the per-turn count lines
RE_RAIDER = re.compile(r"turn (\d+) \| (.*?) \| player (\d+) (.*?) \| at (-?\d+,-?\d+) \| (.*)$")
RE_RAIDER_COUNT = re.compile(r"turn (\d+) \| count \| player (\d+) .*?\| raiders (\d+) \| in port (\d+) \| at sea (\d+) \| carried (\d+)")
RE_AIRLIFT = re.compile(r"turn (\d+) airlift (.+?) unitAI (-?\d+) from (.+?) \((-?\d+),(-?\d+)\) to (.+?) \((-?\d+),(-?\d+)\)")
GUADALCANAL = (87, 34)
# build 30: Stalin's diplomacy (WW2_Diplomacy.log)
STALIN = "5"   # the USSR, Stalin's (Paranoid) player
RE_LOGSTAMP = re.compile(r"^\[(?!Stalin\])[^\]]*\]\s*")   # logMsg's time stamp
RE_LENDLEASE = re.compile(r"WW2 turn (\d+): Lend-Lease: player (\d+) (helped|refused) player (\d+)")
RE_HANDOVER = re.compile(r"WW2 turn (\d+): (Soviet handover.*)$")
RE_ATTITUDE = re.compile(r"ATTITUDE (.+?) toward (.+?): (\S+) ([+-]\d+) \((first reading|was (\S+) ([+-]\d+))\)")
# Dec 2026: the victory report at the top. The mod writes one "WW2 game over" line to PythonDbg.log when the
# game ends (CvWWIIEventManager.ww2LogGameOver); without it, the victory cities of the last logged turn are counted.
RE_VICTORY = re.compile(r"Victory!\s+Team (\d+) achieves an? (.+?) [Vv]ictory")  # the game's own line (CvEventManager.onVictory)
RE_GAMEOVER = re.compile(r"WW2 game over turn (\d+) \| winner (-?\d+) (.*?) \| victory (\S+) \| victory cities Japan side (\d+) Allied side (\d+) India (\d+) of (\d+)")
RE_CIVILWAR = re.compile(r"WW2 civil war over turn (\d+) \| victor (\d+) ")  # build 36: ww2CheckCivilWar
RE_CHINA = re.compile(r"WW2 china turn (\d+) (\S+) player (\d+) \| (.*?) \|(.*)$")  # build 36: ww2LogChina
JAPANESE_SIDE = ("0", "8")                      # Japan and Siam, as the mod's victory checks count them
ALLIED_SIDE = ("1", "2", "3", "4", "5", "7")    # America, Commonwealth, Nationalist China, Netherlands, Russia, Communist China
INDIA = "6"
TIME_LIMIT_TURN = 216                           # January 1950
WINNER_TEAMS = {"0": "Japan", "1": "the Allies (the United States team)", "6": "India"}


def turn_date(turn):
    """Game date of a turn as the map shows it (two turns a month, turn 22 = Early Dec 1941), as CvGame::ww2DateText."""
    half = (1941 * 12 + 11) * 2 + (turn - 22)
    months = max(half, 0) // 2
    return "%s %s %d" % ("Early" if half % 2 == 0 else "Late",
                         "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()[months % 12], months // 12)


def victory_report(dbg, owners):
    """The lines that open the summary: who won and how, or that nobody won, with the victory-city tally.

    From the mod's "WW2 game over" line (Dec 2026); for older runs from the game's own "Victory! Team N
    achieves a <kind> victory" line, with the tally of the last turn in WW2_Objectives.log.
    """
    over = victory = None
    for line in dbg:
        m = RE_GAMEOVER.search(line)
        if m:
            over = m
        m = RE_VICTORY.search(line)
        if m:
            victory = m
    tally = None  # (turn, japan, allies, india, others, total)
    if over:
        jap, ally, india, total = int(over.group(5)), int(over.group(6)), int(over.group(7)), int(over.group(8))
        tally = (int(over.group(1)), jap, ally, india, total - jap - ally - india, total)
    elif owners:
        last = max(max(hist) for hist in owners.values())
        count = collections.Counter()
        for hist in owners.values():
            if last in hist:
                o = hist[last][0]
                count["j" if o in JAPANESE_SIDE else "a" if o in ALLIED_SIDE else "i" if o == INDIA else "o"] += 1
        tally = (last, count["j"], count["a"], count["i"], count["o"], sum(count.values()))

    if over:
        winner, kind = over.group(2), {"VICTORY_TIME": "Time", "VICTORY_CONQUEST": "Conquest", "VICTORY_DOMINATION": "Domination", "NO_VICTORY": ""}.get(over.group(4), over.group(4))
        turn = int(over.group(1))
    elif victory:
        winner, kind, turn = victory.group(1), victory.group(2).strip(), None
    else:
        winner, kind, turn = None, None, None
    if turn is None and tally and kind is not None:
        turn = tally[0] + 1  # the game ends at the start of the turn after the last logged one
    held = {"0": 1, "1": 2, "6": 3}  # winner team -> its place in tally

    lines = []
    if kind is None:
        if tally and tally[0] >= TIME_LIMIT_TURN - 1:
            lines.append("**No victory recorded: the run reached the time limit (turn %d), but its logs name no winner.**" % TIME_LIMIT_TURN)
        elif tally:
            lines.append("**No victory: the game was still going when the run ended (last logged turn %d, %s).**" % (tally[0], turn_date(tally[0])))
        else:
            lines.append("**Victory: unknown.** No victory line in PythonDbg.log and no WW2_Objectives.log (logging off?).")
            return lines
    elif kind == "":
        lines.append("**No victory: the time limit was reached at turn %d (%s) with no winner, a tie on victory cities.**" % (turn, turn_date(turn)))
    else:
        name = WINNER_TEAMS.get(winner, "Team %s" % winner)
        when = "at turn %d (%s)" % (turn, turn_date(turn))
        n = tally[held[winner]] if tally and winner in held else None
        of = tally[5] if tally else 20
        if kind == "Conquest":
            lines.append("**%s won by capturing all %d victory cities %s.**" % (name, of, when))
        elif kind == "Domination" and winner == "0":
            # build 34: the America Sues for Peace event (WW2Peace.py)
            lines.append("**Japan won a Domination victory %s: America sued for peace.**" % when)
        elif kind == "Domination" and winner == "1":
            lines.append("**%s won a Domination victory %s: Japan accepted the surrender.**" % (name, when))
        elif kind == "Time":
            if n is not None:
                lines.append("**%s won a Time victory %s, holding %d of %d victory cities.**" % (name, when, n, of))
            else:
                lines.append("**%s won a Time victory %s.**" % (name, when))
        else:
            lines.append("**%s won a %s victory %s.**" % (name, kind, when))
    # build 34: a refused offer is part of how the game ended (WW2Surrender.py and WW2Peace.py write these lines)
    for line in dbg:
        for key in ("Japan refused to surrender (coup)", "America refused to sue for peace (MacArthur's coup)"):
            i = line.find(key)
            if i != -1:
                j = line.find("WW2 turn ")
                lines.append("")
                lines.append("Coup: %s" % line[j if j != -1 else i:].strip())
    if tally:
        lines.append("")
        src = "at the end of the game" if over else "at the last logged turn, %d (%s)" % (tally[0], turn_date(tally[0]))
        lines.append("Victory cities %s: Japan side %d, Allied side %d, India %d, others %d (of %d)." % ((src,) + tally[1:]))
    return lines


def china_report(dbg, cap):
    """Build 36: the Chinese civil war of a run that played on after an Allied win (Start-Autorun.ps1 -PastVictory).

    From the mod's "WW2 china" lines: both Chinas when the map of 1946 is drawn (VJ), every 10 turns after it and at
    the end. No lines at all: the run was not of that kind, so there is no section.
    """
    rows = []
    for line in dbg:
        m = RE_CHINA.search(line)
        if m:
            rows.append((int(m.group(1)), m.group(2), m.group(3),
                         dict((k, int(v)) for k, v in RE_FIELD.findall(m.group(4))),
                         [c.strip() for c in m.group(5).split(",") if c.strip()]))
    if not rows:
        return []
    lines = ["## Chinese civil war", ""]
    vj = [r for r in rows if r[1] == "VJ"]
    if not vj:
        lines += ["No civil war stage: the map of 1946 was never drawn in this run, because Japan won or nobody did before the end.", ""]
        return lines
    start = vj[0][0]
    last = max(r[0] for r in rows)
    ended = any(r[1] == "end" for r in rows)
    first = dict((r[2], r) for r in vj)
    final = dict((r[2], r) for r in rows if r[0] == last)
    names = {"3": "Nationalist China", "7": "Communist China"}
    lines.append("The map of 1946 was drawn on turn %d (%s). Last count: turn %d (%s)%s." % (
        start, turn_date(start), last, turn_date(last), "" if ended else "; the run did not reach its end"))
    lines.append("")
    lines.append("| | Turn | Cities | Population | Land units | Planes | Ships | Power | Production |")
    lines.append("|---|---:|---:|---:|---:|---:|---:|---:|---:|")
    for r in rows:
        f = r[3]
        lines.append("| %s | %d | %s |" % (names[r[2]], r[0], " | ".join(
            str(f.get(k, 0)) for k in ("cities", "pop", "land", "air", "sea", "power", "production"))))
    lines.append("")
    for p in ("3", "7"):
        if p not in first or p not in final:
            continue
        had, has = first[p][4], final[p][4]
        if not has:
            lines.append("- **%s was wiped out: no cities left.**" % names[p])
            continue
        lines.append("- %s: gained %s; lost %s." % (names[p], ", ".join(c for c in has if c not in had) or "nothing",
                                                    ", ".join(c for c in had if c not in has) or "nothing"))
    over = [m for m in (RE_CIVILWAR.search(l) for l in dbg) if m]
    if over:
        lines.append("- **The Chinese Civil War ended on turn %s (%s). The victor: %s.**" % (
            over[0].group(1), turn_date(int(over[0].group(1))), names.get(over[0].group(2), "player " + over[0].group(2))))
    else:
        lines.append("- Nobody won the civil war: both Chinas still had cities at the end.")
    taken = [m for m in (RE_CAPTURE.search(l) for l in cap or []) if m and int(m.group(1)) > start and
             (m.group(6) in names or m.group(8) in names)]
    lines.append("")
    if taken:
        lines.append("Cities of the two Chinas that changed hands after that: " + "; ".join(
            "T%s %s, %s to %s" % (m.group(1), m.group(3), m.group(7).strip(), m.group(9).strip()) for m in taken) + ".")
    else:
        lines.append("No city of the two Chinas changed hands after that.")
    lines.append("")
    return lines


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
    trained = collections.defaultdict(collections.Counter)  # build 22: units that actually came out
    trained_where = collections.defaultdict(collections.Counter)  # (player, unit) -> city
    for line in prod or []:
        m = RE_BUILD.search(line)
        if m:
            turns.add(int(m.group(1)))
            builds[m.group(2)][m.group(4).strip()] += 1
            continue
        m = RE_TRAINED.search(line)
        if m:
            turns.add(int(m.group(1)))
            trained[m.group(2)][m.group(4).strip()] += 1
            trained_where[(m.group(2), m.group(4).strip())][m.group(3).strip()] += 1

    w("# Run summary: %s" % os.path.abspath(folder))
    w("")
    # Dec 2026 (Tigran: the file should start with a victory report): who won and how, or the tally
    obj = read_lines(folder, "WW2_Objectives.log")
    owners = collections.defaultdict(dict)  # (x, y) -> {turn: (owner, name, date, city)}
    for line in obj or []:
        m = RE_OBJECTIVE.search(line)
        if m:
            t = int(m.group(1))
            owners[(int(m.group(4)), int(m.group(5)))][t] = (m.group(6), m.group(7).strip(), m.group(2), m.group(3))
    for line in victory_report(dbg, owners):
        w(line)
    w("")
    if turns:
        w("Turns in the production log: %d to %d." % (min(turns), max(turns)))
        w("")

    # build 21: victory cities and Guadalcanal (WW2_Objectives.log, one line per victory city per turn; read above)
    if obj is None:
        w("Guadalcanal at the end: unknown (WW2_Objectives.log not found; it needs the build 21 DLL and logging on).")
    elif GUADALCANAL not in owners:
        w("Guadalcanal at the end: not in WW2_Objectives.log (razed, or no city at 87,34).")
    else:
        hist = owners[GUADALCANAL]
        last = max(hist)
        owner, oname, date = hist[last][0], hist[last][1], hist[last][2]
        since = last
        for t in sorted(hist, reverse=True):
            if hist[t][0] != owner:
                break
            since = t
        w("Guadalcanal at the end (turn %d, %s): owner %s (%s), since turn %d (%s)." % (
            last, date, oname, owner, since, hist[since][2]))
    w("")
    if owners:
        w("## Victory cities at the end (WW2_Objectives.log)")
        w("")
        w("| City | Plot | Owner at the end | Since turn | Owners during the run |")
        w("|---|---|---|---:|---|")
        for xy in sorted(owners):
            hist = owners[xy]
            last = max(hist)
            owner = hist[last][0]
            since = last
            for t in sorted(hist, reverse=True):
                if hist[t][0] != owner:
                    break
                since = t
            seq = []
            for t in sorted(hist):
                if not seq or seq[-1] != hist[t][1]:
                    seq.append(hist[t][1])
            w("| %s | %d,%d | %s | %d | %s |" % (hist[last][3], xy[0], xy[1], hist[last][1], since, " > ".join(seq)))
        w("")

    # build 21: every city that changed hands (WW2_Captures.log)
    cap = read_lines(folder, "WW2_Captures.log")
    out.extend(china_report(dbg, cap))
    if cap is not None:
        w("## Cities that changed hands (WW2_Captures.log)")
        rows = [RE_CAPTURE.search(l) for l in cap]
        rows = [m for m in rows if m]
        if not rows:
            w("None.")
        else:
            w("")
            w("| Turn | Date | City | Plot | From | To | How |")
            w("|---:|---|---|---|---|---|---|")
            for m in rows:
                w("| %s | %s | %s | %s,%s | %s | %s | %s |" % (m.group(1), m.group(2), m.group(3), m.group(4), m.group(5),
                  m.group(7).strip(), m.group(9).strip(), m.group(10).strip()))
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

    w("## Great people and emigration (build 29)")
    born = [l for l in dbg if l.startswith("PY:WW2 great person turn ")]
    emig = read_lines(folder, "WW2_Emigration.log") or []
    emig = [l for l in emig if " emigration " in l]
    if not born and not emig:
        w("No great person or emigration lines (they start with build 29).")
    else:
        w("Great Generals and Great Leaders born (build 30 logs only these two): %d." % len(born))
        for l in born:
            w("- " + l[len("PY:WW2 great person "):])
        w("")
        w("Encourage Emigration used: %d times." % len(emig))
        for l in emig:
            w("- " + l.split("] ", 1)[-1].strip())
    w("")

    w("## Paranoid player: trades, refusals and steal-tech missions (WW2_Paranoid.log, build 30)")
    para = read_lines(folder, "WW2_Paranoid.log") or []
    para = [l.split("] ", 1)[-1].strip() for l in para if l.strip()]
    if not para:
        w("No WW2_Paranoid.log lines (Stalin's Paranoid trait log starts with build 30; none means no trade, refusal or steal-tech mission).")
    else:
        deals = [l for l in para if " trades with " in l]
        refused = [l for l in para if " refuses an offer from " in l or " cancels a running deal with " in l]
        stolen = [l for l in para if "steal-tech mission" in l and l.endswith("stolen")]
        caught = [l for l in para if "steal-tech mission" in l and l.endswith("spy caught")]
        w("Trades made %d, offers refused or deals cancelled %d, techs stolen %d, spies caught %d." % (len(deals), len(refused), len(stolen), len(caught)))
        for l in para:
            w("- " + l)
    w("")
    # build 30 (Tigran, 21 Dec 2026: "full logs about Stalin's international dealings. Any trades, demands, attitude
    # changes"): the [Stalin] lines of WW2_Diplomacy.log, with Lend-Lease to the USSR and the Soviet handovers from
    # PythonDbg.log, in turn order. Attitude lines whose level did not change are counted, not listed (the log has them).
    w("## Stalin's diplomacy (WW2_Diplomacy.log and PythonDbg.log, build 30)")
    dip = [RE_LOGSTAMP.sub("", l).strip() for l in (read_lines(folder, "WW2_Diplomacy.log") or []) if l.strip()]
    stalin = [l for l in dip if "[Stalin] " in l]
    events = []  # (turn, order, text)
    for i, l in enumerate(stalin):
        m = re.search(r"turn (\d+) \(", l)
        events.append((int(m.group(1)) if m else 0, i, l))
    ll_help = ll_refused = 0
    for i, line in enumerate(dbg):
        m = RE_LENDLEASE.search(line)
        if m and m.group(4) == STALIN:
            if m.group(3) == "helped":
                ll_help += 1
            else:
                ll_refused += 1
            events.append((int(m.group(1)), 100000 + i, "turn %s (%s) [Stalin] LEND-LEASE %s %s the USSR (PythonDbg.log)" % (m.group(1), turn_date(int(m.group(1))), who(m.group(2)), m.group(3))))
            continue
        m = RE_HANDOVER.search(line)
        if m:
            events.append((int(m.group(1)), 100000 + i, "turn %s (%s) [Stalin] HANDOVER %s (PythonDbg.log)" % (m.group(1), turn_date(int(m.group(1))), m.group(2).strip())))
    if not dip:
        w("No WW2_Diplomacy.log (its Stalin lines start with the build 30 DLL of 21 Dec 2026; logging must be on in the ini).")
    else:
        def count(word):
            return sum(1 for l in stalin if (" %s " % word) in l)
        att = [l for l in stalin if " ATTITUDE " in l]
        att_level = []
        last = {}  # (from, to) -> last value
        for l in att:
            m = RE_ATTITUDE.search(l)
            if not m:
                continue
            last[(m.group(1), m.group(2))] = (m.group(3), m.group(4))
            if m.group(5) == "first reading" or (m.group(6) or "") != m.group(3):
                att_level.append(l)
        gifts = sum(1 for l in stalin if " DEAL " in l and (" gives: nothing |" in l or l.endswith(" gives: nothing")))
        w("Deals made %d (gifts %d), deals ended %d, offers turned down %d, AI contacts with a person %d, answers %d, wars %d, peace %d, vassal changes %d, first contacts %d, attitude changes %d (level changes or first readings %d), Lend-Lease to the USSR %d sent and %d refused, all nations' diplomacy lines %d." % (
            sum(1 for l in stalin if " DEAL " in l and " DEAL ENDS " not in l and " DEAL KEPT " not in l), gifts, sum(1 for l in stalin if " DEAL ENDS " in l), count("REFUSED"), count("CONTACT"), count("ANSWER"),
            count("WAR"), count("PEACE"), count("VASSAL"), count("MEET"), len(att), len(att_level), ll_help, ll_refused, len(dip)))
        # build 30: Allied bribes and the Allied deals Stalin keeps instead of cancelling (Tigran, 21 Dec 2026)
        w("Allied bribes to Stalin %d (%d gold); Allied deals kept that the AI would have cancelled %d." % (
            count("BRIBE"), sum(int(re.search(r" (\d+) gold", l).group(1)) for l in stalin if " BRIBE " in l and re.search(r" (\d+) gold", l)), count("KEPT")))
        w("In an autorun every nation is AI, and the stock AI makes demands, requests and threats only to human players, so CONTACT and ANSWER lines come only from human games.")
        if last:
            w("")
            w("Attitude at the last reading:")
            w("")
            w("| Nation | Stalin toward it | It toward Stalin |")
            w("|---|---|---|")
            nations = []
            for (a, b) in last:
                other = b if "(%s)" % STALIN in a else a
                if other not in nations:
                    nations.append(other)
            for n in nations:
                to = [v for (a, b), v in last.items() if b == n]
                fr = [v for (a, b), v in last.items() if a == n]
                w("| %s | %s | %s |" % (n, ("%s %s" % to[0]) if to else "-", ("%s %s" % fr[0]) if fr else "-"))
        w("")
        listed = [e for e in events if " ATTITUDE " not in e[2] or e[2] in att_level]
        listed.sort()
        w("In turn order (attitude lines only where the level changed or on the first reading):")
        for e in listed:
            w("- " + e[2].replace("[Stalin] ", "", 1))
    w("")
    # build 30 fix: atomic bomb drops (game 3 looked like "no bomb dropped": the log had no drop lines)
    w("## Atomic bombs (WW2_Nuclear.log and PythonDbg.log)")
    nuc = [l.split("] ", 1)[-1].strip() for l in (read_lines(folder, "WW2_Nuclear.log") or []) if l.strip()]
    drops = [l for l in nuc if " atomic bomb " in l and (l.endswith(": dropped") or l.endswith("no drop") or l.endswith("nuclear interception"))]
    bases = [l for l in nuc if " rebases to " in l]
    det = [l.strip() for l in (dbg or []) if "Nuke detonated at" in l]
    if drops:
        w("Dropped %d, met by fighters %d, stopped by interception %d; forward-base moves %d." % (
            sum(1 for l in drops if l.endswith(": dropped")), sum(1 for l in drops if l.endswith("no drop")),
            sum(1 for l in drops if l.endswith("interception")), len(bases)))
        w("Tactical strikes on big stacks: %d (build 32)." % sum(1 for l in nuc if " tactical strike on a stack " in l))
        # build 36: the surrender needs two American or British bombs on home-island cities
        home = [l for l in nuc if "bombs on the home islands: " in l and not l.endswith("on a city there: 0")]
        if home:
            w("American or British bombs on home-island cities (the surrender needs 2): %s." % ", ".join([h.split(":", 1)[0] for h in home[:4]]))
        for l in drops:
            w("- " + l)
    else:
        w("No drop lines in WW2_Nuclear.log (they start with build 30); PythonDbg.log detonations: %d%s; forward-base moves %d." % (
            len(det), (" (" + ", ".join(x.split("detonated at", 1)[-1].strip() for x in det) + ")") if det else "", len(bases)))
    w("")
    # build 30: Douglas MacArthur (WW2_MacArthur.log): relocations, leaps, Manila return, death at sea
    w("## MacArthur (WW2_MacArthur.log, build 30)")
    mac = [l.split("] ", 1)[-1].strip() for l in (read_lines(folder, "WW2_MacArthur.log") or []) if l.strip()]
    if not mac:
        w("No WW2_MacArthur.log lines (no leap, relocation, Manila return or death; the log starts with build 30).")
    else:
        w("Leaps %d, killed in the field and moved %d, Manila return %d, lost at sea %d, boarded a task force %d, moved to Tokyo %d." % (
            sum(1 for l in mac if " leap: " in l), sum(1 for l in mac if "killed in the field" in l),
            sum(1 for l in mac if "Manila retaken" in l), sum(1 for l in mac if "LOST AT SEA" in l),
            sum(1 for l in mac if " boards " in l), sum(1 for l in mac if "TOKYO: " in l)))
        for l in [x for x in mac if " leap: " not in x][:20]:
            w("- " + l)
    w("")
    w("## Fukkaku Garrisons (WW2_Fukkaku.log, build 30)")
    fuk = read_lines(folder, "WW2_Fukkaku.log") or []
    fuk = [l.split("] ", 1)[-1].strip() for l in fuk if l.strip()]
    if not fuk:
        w("No WW2_Fukkaku.log lines (it starts with build 30).")
    else:
        built = [l for l in fuk if "appears (" in l]
        lost = [l for l in fuk if ": killed by player " in l]
        tunnels = [l for l in fuk if "builds BUILDING_TUNNEL_COMPLEX" in l]
        fires = [l for l in fuk if " cave fire at " in l]
        floors = [l for l in fuk if "stopped at the floor" in l]
        nostarve = [l for l in fuk if "does not starve" in l]
        defs = [l for l in fuk if " defends against " in l]
        held = [l for l in defs if l.endswith("attacker killed") or l.endswith("attacker withdrew")]
        hit = sum(int(m.group(1)) for m in (re.search(r": (\d+) units hit", l) for l in fires) if m)
        dmg = sum(int(m.group(1)) for m in (re.search(r"units hit, (\d+) damage", l) for l in fires) if m)
        odds = [int(m.group(1)) + int(m.group(2)) / 10.0 for m in (re.search(r"attacker win odds (\d+)\.(\d)", l) for l in defs) if m]
        w("Appeared %d, killed %d, Tunnel Complexes built %d; defended %d times (held %d, lost %d, attackers killed %d), average attacker win odds %s; cave fires %d (%d units hit, %d damage); bombardment stopped at the floor %d times; starvation skipped %d times." % (
            len(built), len(lost), len(tunnels), len(defs), len(held), len(defs) - len(held), len([l for l in defs if l.endswith("attacker killed")]),
            ("%.1f%%" % (sum(odds) / len(odds))) if odds else "n/a", len(fires), hit, dmg, len(floors), len(nostarve)))
        counts = [l for l in fuk if " Fukkaku Garrisons" in l and " has " in l]
        if counts:
            w("Counts per nation (when they changed): " + "; ".join(counts[-12:]))
        for l in tunnels + fires + lost:
            w("- " + l)
    w("")
    w("## Economy (PythonDbg.log, build 23)")
    economy = collections.defaultdict(dict)  # player -> turn -> fields
    for line in dbg:
        m = RE_ECONOMY.match(line)
        if m:
            names.setdefault(m.group(2), m.group(3))
            economy[m.group(2)][int(m.group(1))] = dict((k, int(v)) for k, v in RE_FIELD.findall(m.group(4)))
    if not economy:
        w("No economy lines logged (they start with the build 23 Python of 12 Dec 2026).")
    else:
        w("End-of-turn figures: gold in the treasury, net gold per turn, beakers per turn, production of all cities.")
        w("")
        w("| Nation | Turns | Gold | Lowest gold | Net gold/turn | Turns losing gold | Tax / science | Beakers | Production | Cities | Units | Turns on strike |")
        w("|---|---|---|---|---|---:|---|---|---|---|---|---:|")
        for p in sorted(economy, key=lambda x: int(x)):
            t = economy[p]
            a, b = t[min(t)], t[max(t)]
            low = min(t, key=lambda k: t[k].get("gold", 0))
            arrow = lambda k: "%d -> %d" % (a.get(k, 0), b.get(k, 0))
            w("| %s | %d-%d | %s | %d (T%d) | %s | %d | %d%% / %d%% | %s | %s | %s | %s | %d |" % (
                who(p), min(t), max(t), arrow("gold"), t[low].get("gold", 0), low, arrow("net"),
                sum(1 for k in t if t[k].get("net", 0) < 0), b.get("tax", 0), b.get("science", 0),
                arrow("beakers"), arrow("production"), arrow("cities"), arrow("units"),
                sum(t[k].get("strike", 0) for k in t)))
        if any("techs" in e for t in economy.values() for e in t.values()):
            w("")
            w("Techs (build 29 lines): techs known at the last turn, and the turn of the first Future Tech.")
            w("")
            for p in sorted(economy, key=lambda x: int(x)):
                t = economy[p]
                ft = [k for k in sorted(t) if t[k].get("future", 0) > 0]
                w("- %s: %d techs, %d Future Tech%s" % (who(p), t[max(t)].get("techs", 0), t[max(t)].get("future", 0),
                    ", first on turn %d" % ft[0] if ft else ""))
        for p in ECONOMY_TREND:
            t = economy.get(p)
            if not t:
                continue
            w("")
            w("%s by turn:" % who(p))
            w("")
            w("| Turn | Gold | Net | Income | Costs (units, cities) | Tax / science | Beakers | Commerce | Production | Cities | Pop | Units |")
            w("|---:|---:|---:|---:|---|---|---:|---:|---:|---:|---:|---:|")
            first, last = min(t), max(t)
            for turn in sorted(k for k in t if (k - first) % ECONOMY_STEP == 0 or k == last):
                e = t[turn]
                g = lambda k: e.get(k, 0)
                w("| %d | %d | %+d | %d | %d (%d, %d) | %d%% / %d%% | %d | %d | %d | %d | %d | %d |" % (
                    turn, g("gold"), g("net"), g("income"), g("costs"), g("unitcost"), g("citycost"),
                    g("tax"), g("science"), g("beakers"), g("commerce"), g("production"),
                    g("cities"), g("pop"), g("units")))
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
        w("From build 30 the log holds only new wonder and project choices (every AI nation) and the brake lines; "
          "older logs also had every AI USA/CW/Dutch unit and building choice.")
    if trained:
        w("")
        w("Units actually finished (build 22 \"trained\" lines):")
        w("")
        for p in sorted(trained, key=lambda x: int(x)):
            total = sum(trained[p].values())
            top = ", ".join("%s %d" % (b, n) for b, n in trained[p].most_common(TOP))
            w("- **%s**: %d units. %s" % (who(p), total, top))
        for (p, unit), cities in sorted(trained_where.items()):
            if p == "1" and unit == "Garrison":
                w("- AI USA Garrisons by city: %s" % ", ".join("%s %d" % kv for kv in cities.most_common(10)))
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

    # build 21: the AI US invasion plan and transport decisions
    if trans is not None:
        plans = collections.Counter()
        first_plan = {}
        decisions = collections.Counter()
        strikes = []
        for line in trans:
            m = RE_PLAN.search(line)
            if m:
                if m.group(2) == "0":
                    plans[m.group(3)] += 1
                    first_plan.setdefault(m.group(3), int(m.group(1)))
                continue
            m = RE_DECISION.search(line)
            if m:
                kind = m.group(5).split(" (")[0]
                decisions[kind] += 1
                if kind.startswith("strike") or kind.startswith("assault sails"):
                    strikes.append("turn %s: %s | %s | %s" % (m.group(1), m.group(5), m.group(6), m.group(9)))
        if plans or decisions:
            w("## AI US invasions (WW2_Transports.log)")
            if plans:
                w("First target, by number of turns: %s." % ", ".join("%s %d (from turn %d)" % (c, n, first_plan[c]) for c, n in plans.most_common(5)))
            if decisions:
                w("Transport decisions: %s." % ", ".join("%s %d" % kv for kv in decisions.most_common()))
            airlifts = collections.Counter()
            for line in trans:
                m = RE_AIRLIFT.search(line)
                if m:
                    airlifts[m.group(7).strip()] += 1
            if airlifts:
                w("Airlifts by destination: %s." % ", ".join("%s %d" % kv for kv in airlifts.most_common(10)))
            if strikes:
                w("")
                w("Groups that sailed (first 25; strike numbers: loaded units in port, units wanted, turns waited; assault numbers: cargo, ships in the stack, warships):")
                w("")
                for s in strikes[:25]:
                    w("- " + s)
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

    raids = read_lines(folder, "WW2_AirRaids.log")
    w("## Hangar and Port raids (WW2_AirRaids.log, build 23)")
    if raids is None:
        w("WW2_AirRaids.log not found (no raid flown, or a build before 23).")
    else:
        outcomes = collections.defaultdict(collections.Counter)   # (player, kind) -> outcome counts
        targets = collections.defaultdict(collections.Counter)    # (player, kind) -> target city counts
        first = {}
        unread = []
        totals = collections.defaultdict(collections.Counter)  # build 30: player -> per-turn "raid totals" sums
        for line in raids:
            m = re.search(r"turn (\d+) player (\d+) raid totals: raids (\d+) \(sunk (\d+) destroyed (\d+) damaged (\d+) miss (\d+) "
                          r"intercepted (\d+) no target (\d+)\), carrier planes flying from land (\d+)", line)
            if m:
                for i_, k_ in enumerate(("raids", "sunk", "destroyed", "damaged", "miss", "intercepted", "no target", "carrier planes from land")):
                    totals[m.group(2)][k_] += int(m.group(i_ + 3))
                totals[m.group(2)]["turns with raids"] += 1 if int(m.group(3)) else 0
                continue
            if "flies from land" in line:
                continue
            m = RE_AIRRAID.search(line)
            if m:
                key = (m.group(2), m.group(3))
                outcomes[key][m.group(11)] += 1
                targets[key][m.group(7).strip()] += 1
                first.setdefault(key, int(m.group(1)))
                continue
            # build 24: the build 23 runs said "No raids logged" though Japan flew 85-113 raids a game. A looser
            # reading counts any raid line the full pattern misses (names with odd characters, a cut line).
            m = RE_AIRRAID_LOOSE.search(line)
            if m:
                key = (m.group(2), m.group(3))
                outcomes[key][m.group(5) or "unread"] += 1
                targets[key][(m.group(4) or "?").strip()] += 1
                first.setdefault(key, int(m.group(1)))
            elif line.strip():
                unread.append(line)
        if not outcomes:
            w("No raids logged (%d lines in the file)." % len(raids))
        if unread:
            w("- %d lines not read as raids; the first: %s" % (len(unread), unread[0][:200]))
        for p_ in sorted(totals, key=int):
            t_ = totals[p_]
            w("- %s per-turn totals: %d raids on %d turns (sunk %d, destroyed %d, damaged %d, miss %d, intercepted %d, no target %d); "
              "carrier planes flying from land %d." % (who(p_), t_["raids"], t_["turns with raids"], t_["sunk"], t_["destroyed"],
              t_["damaged"], t_["miss"], t_["intercepted"], t_["no target"], t_["carrier planes from land"]))
        for key in sorted(outcomes, key=lambda k: (int(k[0]), k[1])):
            c = outcomes[key]
            w("- %s, %s raids: %d (first on turn %d): %s. Main targets: %s." % (
                who(key[0]), key[1], sum(c.values()), first[key],
                ", ".join("%s %d" % kv for kv in c.most_common()),
                ", ".join("%s %d" % kv for kv in targets[key].most_common(5))))
    w("")

    tf = read_lines(folder, "WW2_TaskForce.log")
    w("## Task forces (WW2_TaskForce.log, build 24)")
    if tf is None:
        w("WW2_TaskForce.log not found (no task force formed, or a build before 24).")
    else:
        counts = collections.defaultdict(collections.Counter)  # nation -> event counts
        taken = []
        for line in tf:
            m = re.search(r"Turn (\d+) \(([^)]*)\) (.+?) TF(\d+) \[(\w+)\]: (.*)", line)
            if not m:
                continue
            nation, text_ = m.group(3), m.group(6)
            for word, label in (("new task force", "formed"), ("SAILS", "sailed"), ("arrived at", "arrived"),
                                ("LANDING", "landed"), ("TAKEN", "took a city"), ("back to port", "turned home"),
                                ("disbanded", "disbanded"), ("lost", "ships lost")):
                if word in text_:
                    counts[nation][label] += 1
            if "TAKEN" in text_:
                taken.append("%s TF%s turn %s (%s): %s" % (nation, m.group(4), m.group(1), m.group(2), text_))
        if not counts:
            w("No task force lines (%d lines in the file)." % len(tf))
        for nation in sorted(counts):
            w("- %s: %s." % (nation, ", ".join("%s %d" % kv for kv in counts[nation].most_common())))
        for t in taken:
            w("- " + t)
        # build 25: the Kido Butai task force and why no new task force formed. Build 25b: every line of the
        # Kido Butai's own task force (fast transports joining, sailing, bombers put ashore), 40 at most
        kb = None
        for line in tf:
            if "KIDO BUTAI" in line:
                m = re.search(r"\) (.+?) TF(\d+) \[", line)
                if m:
                    kb = (m.group(1), m.group(2))
        if kb:
            mine = [line.strip() for line in tf if (") %s TF%s [" % kb) in line and "called to" not in line]
            for line in mine[:40]:
                w("- " + line)
            if len(mine) > 40:
                w("- ... %d more Kido Butai lines" % (len(mine) - 40))
        else:
            for line in tf:
                if "KIDO BUTAI" in line or "Kido Butai:" in line:
                    w("- " + line.strip())
        nonew = [line for line in tf if "no new task force" in line]
        if nonew:
            w("- No new task force: %d lines; last: %s" % (len(nonew), nonew[-1].strip()))
    w("")

    # build 32: workers lost and captured (Tigran 22 Dec 2026: "log total worker deaths and captures")
    workers = read_lines(folder, "WW2_Workers.log")
    w("## Workers lost and captured\n")
    if workers is None:
        w("WW2_Workers.log not found (no worker lost, or a build before 32).")
    else:
        kinds = ("malaria", "captured", "captured and disbanded", "killed", "lost")
        lost, took = collections.defaultdict(collections.Counter), collections.Counter()
        for line in workers:
            m = re.search(r"turn (\d+) \| ([a-z ]+) \| player (\d+) \S+ \| (.*?) \| (.*)$", line)
            if m and m.group(2) in kinds:
                lost[m.group(3)][m.group(2)] += 1
                c = re.match(r"by player (\d+) .*, now ", m.group(5))
                if c:
                    took[c.group(1)] += 1
        for p_ in sorted(set(lost) | set(took), key=int):
            w("- %s: %s; took %d from others." % (who(p_), ", ".join("%s %d" % (k, lost[p_][k]) for k in kinds), took[p_]))
        w("- All nations: %s." % ", ".join("%s %d" % (k, sum(c[k] for c in lost.values())) for k in kinds))
    w("")

    # build 30: mine warfare (Tigran 19 Dec 2026: "who when and how laid down mines, sweped them and mine damage")
    mines = read_lines(folder, "WW2_Mines.log")
    w("## Mines (WW2_Mines.log, build 30)")
    if mines is None:
        w("WW2_Mines.log not found (no mine laid, swept or hit, or a build before 30).")
    else:
        stat = collections.defaultdict(collections.Counter)   # player -> counts
        first = {}
        sunk_list = []
        teams = {}   # "team N" -> its players, for mines laid by a team of several nations
        unread = 0
        for line in mines:
            # build 34: AI fleets sailing out of a minefield, destroyers leaving their fleet to sweep
            e = re.search(r"turn (\d+) (leave|detach) player (\d+):", line)
            if e:
                stat[e.group(3)]["fleets left a minefield" if e.group(2) == "leave" else "destroyers sent to sweep"] += 1
                first.setdefault((e.group(3), e.group(2)), int(e.group(1)))
                continue
            m = RE_MINE.search(line)
            if not m:
                unread += 1 if line.strip() else 0
                continue
            t, act, p_, unit, name, x, y, rest = int(m.group(1)), m.group(2), m.group(3), m.group(5), m.group(6), m.group(7), m.group(8), m.group(10)
            s = stat[p_]
            first.setdefault((p_, act), t)
            if act == "lay":
                how = "aircraft" if "by aircraft" in rest else "ship"
                if "intercepted" in rest:
                    s["lay intercepted"] += 1
                    continue
                f = re.search(r"dropped (\d+) armed (\d+) \| mines (\d+) -> (\d+)", rest)
                s["lay missions by " + how] += 1
                if f:
                    s["mines dropped"] += int(f.group(1))
                    s["mines armed"] += int(f.group(2))
                    s["mines added"] += int(f.group(4)) - int(f.group(3))
            elif act == "sweep":
                f = re.search(r"removed (\d+)", rest)
                s["sweeps"] += 1
                s["mines swept"] += int(f.group(1)) if f else 0
            elif act == "cost":   # build 35 (Tigran 27 Dec 2026): each mine-laying mission costs 10% health
                f = re.search(r"health cost (\d+)", rest)
                s["health lost laying mines"] += int(f.group(1)) if f else 0
            elif act == "lucky":   # build 30 (Tigran 21 Dec 2026): a Work Boat slipped through unharmed
                s["lucky passages"] += 1
            elif act == "hit":
                f = re.search(r"damage (\d+) \| health (-?\d+) of (\d+) \| sunk (\d) \| laid by (?:player (\d+)|(.+))", rest)
                s["hits taken"] += 1
                if f:
                    s["damage taken"] += int(f.group(1))
                    layer = f.group(5) or "?"
                    # build 30b: "laid by team N: player A X, player B Y" (mines belong to a team, not a nation)
                    tm = re.match(r"team (\d+):(.*)", f.group(6) or "")
                    if tm:
                        members = re.findall(r"player (\d+)", tm.group(2))
                        layer = members[0] if len(members) == 1 else "team " + tm.group(1)
                        if len(members) > 1:
                            teams[layer] = members
                    stat[layer]["hits inflicted"] += 1
                    stat[layer]["damage inflicted"] += int(f.group(1))
                    if f.group(4) == "1":
                        s["ships sunk by mines"] += 1
                        stat[layer]["ships sunk with mines"] += 1
                        sunk_list.append("turn %d: %s %s \"%s\" at %s,%s, mines of %s" % (t, who(p_), unit, name, x, y, who(layer) if layer not in teams else layer))
        if not stat:
            w("No mine lines (%d lines in the file)." % len(mines))
        if unread:
            w("- %d lines not read." % unread)
        order = ("lay missions by aircraft", "lay missions by ship", "lay intercepted", "mines dropped", "mines armed",
                 "mines added", "sweeps", "mines swept", "hits taken", "damage taken", "ships sunk by mines", "lucky passages",
                 "hits inflicted", "damage inflicted", "ships sunk with mines", "health lost laying mines", "fleets left a minefield", "destroyers sent to sweep")
        for p_ in sorted(stat, key=lambda k: int(k) if k.isdigit() else 99):
            s = stat[p_]
            name_ = who(p_) if p_ not in teams else "%s (%s; mines of any of them)" % (p_, ", ".join(who(m) for m in teams[p_]))
            w("- %s: %s." % (name_, ", ".join("%s %d" % (k, s[k]) for k in order if s[k])))
            starts = ", ".join("%s turn %d" % (a, first[(p_, a)]) for a in ("lay", "sweep", "hit", "leave", "detach") if (p_, a) in first)
            if starts:
                w("  - first: %s" % starts)
        for x in sunk_list[:20]:
            w("- sunk " + x)
        if len(sunk_list) > 20:
            w("- ... %d more ships sunk by mines" % (len(sunk_list) - 20))
    w("")

    # build 35: the AI strike plan (Tigran 27 Dec 2026: defenses first, then air strikes, ships, then troops)
    plan = read_lines(folder, "WW2_StrikePlan.log")
    w("## Strike plans (WW2_StrikePlan.log, build 35)")
    if plan is None:
        w("WW2_StrikePlan.log not found (a build before 35, or no AI nation had troops next to an enemy city).")
    else:
        pst = collections.defaultdict(collections.Counter)
        ends = []
        for line in plan:
            m = re.search(r"turn (\d+) player (\d+) (.*?): (.*)$", line)
            if not m:
                continue
            p_, text = m.group(2), m.group(4)
            if text.startswith("new plan on"):
                pst[p_]["plans"] += 1
            elif " bombs the defenses of " in text:
                pst[p_]["defense bombings"] += 1
            elif " flies an air strike on " in text:
                pst[p_]["air strikes"] += 1
            elif " fires on " in text:
                pst[p_]["ship bombardments"] += 1
            elif text.startswith("troops wait at"):
                pst[p_]["turns troops waited"] += 1
            elif " ends: the city is now held by player " in text:
                pst[p_]["targets that changed hands"] += 1
                ends.append("turn %s: %s" % (m.group(1), text))
            elif " ends: " in text:
                pst[p_]["plans dropped"] += 1
        order = ("plans", "defense bombings", "air strikes", "ship bombardments", "turns troops waited", "targets that changed hands", "plans dropped")
        for p_ in sorted(pst, key=int):
            w("- %s: %s." % (who(p_), ", ".join("%s %d" % (k, pst[p_][k]) for k in order if pst[p_][k])))
        for e in ends[:15]:
            w("  - " + e)
    w("")

    # build 30: raiders (Tigran 21 Dec 2026: "Anything sunk, pillaged? Do they even understand what is their purpose?")
    raiders = read_lines(folder, "WW2_Raiders.log")
    w("## Raiders (WW2_Raiders.log, build 30)")
    if raiders is None:
        w("WW2_Raiders.log not found (no Hilfskreuzer or Submarine I/II in play, or a build before 30).")
    else:
        port = collections.Counter()
        sea = collections.Counter()
        rstat = collections.defaultdict(collections.Counter)   # player -> counts
        named = collections.defaultdict(collections.Counter)   # (player, name) -> counts
        sank_list = []
        for line in raiders:
            m = RE_RAIDER_COUNT.search(line)
            if m:
                port[m.group(2)] += int(m.group(4))
                sea[m.group(2)] += int(m.group(5))
                continue
            m = RE_RAIDER.search(line)
            if not m:
                continue
            t, name, p_, what = int(m.group(1)), m.group(2), m.group(3), m.group(6)
            s = rstat[p_]
            n = named[(p_, name)]
            if what.startswith("status: in port"):
                n["turns in port"] += 1
            elif what.startswith("status: at sea"):
                n["turns at sea"] += 1
            elif what.startswith("sank "):
                s["sank"] += 1
                n["sank"] += 1
                sank_list.append("turn %d: %s %s %s" % (t, who(p_), name, what))
            elif what.startswith("lost:"):
                s["lost"] += 1
                n["lost"] += 1
            elif what.startswith("pillaged "):
                s["pillaged"] += 1
                n["pillaged"] += 1
                g = re.search(r"gold (\d+)", what)
                s["pillage gold"] += int(g.group(1)) if g else 0
            elif what.startswith("laid mines"):
                s["mine layings"] += 1
                n["mine layings"] += 1
            elif what.startswith("attacks "):
                s["attacks ordered"] += 1
            elif what.startswith("evades "):
                s["evasions"] += 1
            elif what.startswith("new station"):
                s["new stations"] += 1
            elif what.startswith("sails to port"):
                s["repair trips"] += 1
            elif what.startswith("left a task force"):
                s["left task forces"] += 1
        players = sorted(set(port) | set(sea) | set(rstat), key=lambda k: int(k))
        if not players:
            w("No raider lines (%d lines in the file)." % len(raiders))
        order = ("attacks ordered", "sank", "lost", "pillaged", "pillage gold", "mine layings", "evasions", "new stations",
                 "repair trips", "left task forces")
        for p_ in players:
            total = port[p_] + sea[p_]
            share = (" (%d%% at sea)" % (100 * sea[p_] // total)) if total else ""
            w("- %s: raider-turns at sea %d, in port %d%s; %s." % (who(p_), sea[p_], port[p_], share,
              ", ".join("%s %d" % (k, rstat[p_][k]) for k in order if rstat[p_][k]) or "no kills, pillages or mines"))
        for (p_, name) in sorted(named, key=lambda k: (int(k[0]), k[1])):
            n = named[(p_, name)]
            w("  - %s, %s: %s." % (name, who(p_), ", ".join("%s %d" % (k, n[k]) for k in ("turns at sea", "turns in port", "sank", "pillaged", "mine layings", "lost") if n[k]) or "no lines"))
        for x in sank_list[:15]:
            w("- " + x)
        if len(sank_list) > 15:
            w("- ... %d more ships sunk by raiders" % (len(sank_list) - 15))
    research = read_lines(folder, "WW2_Research.log")
    if research:
        w("- AI Japan's Steam Catapults push (WW2_Research.log): %d picks, first: %s; last: %s" % (len(research), research[0].strip(), research[-1].strip()))
    w("")

    # build 25: AI Japan's opening, airlifts, nearby targets, veterans
    def show_log(name, title, keep_all=None, last=5):
        lines = read_lines(folder, name)
        w("## %s (%s, build 25)" % (title, name))
        if lines is None:
            w("%s not found." % name)
            w("")
            return
        lines = [x.strip() for x in lines if x.strip()]
        w("%d lines." % len(lines))
        shown = [x for x in lines if keep_all and any(k in x for k in keep_all)]
        for x in shown[:30]:
            w("- " + x)
        for x in lines[-last:]:
            if x not in shown:
                w("- " + x)
        w("")

    show_log("WW2_JapanOpening.log", "Japanese opening: Manila and Batavia attacks, drafts", ("attacks",))
    airlifts = read_lines(folder, "WW2_Airlifts.log")
    w("## Airlifts (WW2_Airlifts.log, build 25)")
    if airlifts is None:
        w("WW2_Airlifts.log not found.")
    else:
        per = collections.Counter()
        dest = collections.defaultdict(collections.Counter)
        for line in airlifts:
            m = re.search(r"turn (\d+) player (\d+) airlift .*? to (.+?) \(", line)
            if m:
                per[m.group(2)] += 1
                dest[m.group(2)][m.group(3)] += 1
        for p_ in sorted(per):
            w("- %s: %d airlifts; most to %s." % (who(p_), per[p_], ", ".join("%s %d" % kv for kv in dest[p_].most_common(5))))
    w("")
    show_log("WW2_NearbyTarget.log", "Stacks that took a nearby target")
    show_log("WW2_Veterans.log", "Japanese veterans going home to upgrade", ("stranded",), last=3)

    # build 30 step 1: does each idle-stack fix show in the run?
    w("## Idle-stack fixes (build 30 step 1)")
    tl = trans or []
    def count(lines, text):
        return sum(1 for x in (lines or []) if text in x)
    w("- Fix 1, ships in port see their sea: forward shuttle sailed %d times (0 in the build 30 long run), unloaded when stuck %d; "
      "empty hulls sent to waiting troops %d (0 before)." % (count(tl, "forward sails to"), count(tl, "forward has no"), count(tl, "empty hull sent")))
    tfl = tf or []
    hold = collections.Counter()
    land = collections.Counter()
    for x in tfl:
        m = re.search(r"\) (\w+) TF\d+ \[", x)
        if not m:
            continue
        if "defenses hold" in x:
            hold[m.group(1)] += 1
        elif "): LANDING" in x:
            land[m.group(1)] += 1
    w("- Fix 2, landing at the Fortifications floor: %s (long run: America 26, Commonwealth 12, Japan 12 \"defenses hold\")." % (
        ", ".join("%s %d landings / %d held" % (n, land[n], hold[n]) for n in sorted(set(hold) | set(land))) or "no task force lines"))
    conv = collections.Counter()
    fleet = {}
    for x in tl:
        m = re.search(r"player (\d+) settler ship", x)
        if m:
            conv[m.group(1)] += 1
        m = re.search(r"turn (\d+) player (\d+) fleet: troop ships (\d+) \(seats (\d+), aboard (\d+)\) settler ships (\d+)", x)
        if m:
            fleet[m.group(2)] = m.groups()
    prod = read_lines(folder, "WW2_Production.log") or []
    trained_lines = [x for x in prod if " trained " in x]
    settler_built = ("%d" % count(trained_lines, "unitAI 29 ")) if trained_lines else "not logged since the build 30 log slimming"
    w("- Fix 3, no settler ships: trained as settler ships %s (long run: about 80); turned into troop ships %s." % (
        settler_built, ", ".join("%s %d" % (who(p_), n) for p_, n in sorted(conv.items())) or "none"))
    for p_ in sorted(fleet, key=int):
        t_, _, ships, seats, aboard, settler = fleet[p_]
        w("  - %s on turn %s: %s troop ships, %s seats, %s aboard, %s settler ships." % (who(p_), t_, ships, seats, aboard, settler))
    loops = read_lines(folder, "WW2_Loops.log") or []
    from_land = count(raids, "flies from land")  # before the build 30 log slimming: one line per plane
    for x in raids or []:
        m = re.search(r"carrier planes flying from land (\d+)", x)
        if m:
            from_land += int(m.group(1))
    w("- Fix 4, carrier planes on land: flew from land %d times; loop-guard stops of carrier planes %d (212 in the long run, 306 for all planes)." % (
        from_land, sum(1 for x in loops if "no progress" in x and "carrier air" in x)))
    w("- Fighters: loop-guard stops of defense air %d (25 in build 30 game 2)." % sum(1 for x in loops if "no progress" in x and "defense air" in x))
    w("")

    # build 30 step 2: crowded-city supply, production brake, extra US mainland shuttles
    w("## Crowded cities and brake (build 30 step 2)")
    idle = read_lines(folder, "WW2_IdleStacks.log") or []
    crowd = {}
    crowd_peak = {}
    for x in idle:
        m = re.search(r"turn (\d+) player (\d+) crowded: (\d+) units over capacity, (\d+) gold \| (.*)", x)
        if m:
            t_, p_, n_, g_ = int(m.group(1)), m.group(2), int(m.group(3)), int(m.group(4))
            crowd[p_] = (t_, n_, g_, m.group(5).strip())
            if n_ > crowd_peak.get(p_, (0, 0, 0))[1]:
                crowd_peak[p_] = (t_, n_, g_)
    if not crowd:
        w("- No crowded city charged.")
    for p_ in sorted(crowd, key=int):
        t_, n_, g_, cities = crowd[p_]
        pt, pn, pg = crowd_peak[p_]
        w("- %s: peak %d units over capacity (%d gold) on turn %d; last on turn %d: %d units, %d gold: %s" % (who(p_), pn, pg, pt, t_, n_, g_, cities))
    braked = collections.Counter()
    for x in prod:
        m = re.search(r"player (\d+) city (.+?) braked:", x)
        if m:
            braked[(m.group(1), m.group(2))] += 1
    if braked:
        w("- Brake (city turns with a land unit held back): " + ", ".join("%s %s %d" % (who(k[0]), k[1], n) for k, n in braked.most_common(12)))
    else:
        w("- Brake: never used.")
    sh = [x for x in tl if " shuttles: " in x]
    if sh:
        mx = max(int(re.search(r"shuttles: (\d+)", x).group(1)) for x in sh)
        w("- Extra US mainland shuttles on %d turns, up to %d Liberty ships (2 before)." % (len(sh), mx))
    else:
        w("- Extra US mainland shuttles: never needed.")
    # build 34: the ferries (Commonwealth: Australia - New Guinea; US: Pearl Harbor - Saipan)
    fer = collections.Counter()
    fer_troops = collections.Counter()
    for x in tl:
        m = re.search(r"ferry sails to (.+?), troops aboard (\d+)", x)
        if m:
            fer[m.group(1)] += 1
            fer_troops[m.group(1)] += int(m.group(2))
    if fer:
        w("- Ferries (build 34): " + ", ".join("to %s %d trips, %d units" % (k, n, fer_troops[k]) for k, n in fer.most_common(6))
          + "; %d ships joined, %d duties ended." % (count(tl, "joins ferry duty"), count(tl, "ferry duty ends")))
    else:
        w("- Ferries (build 34): no trip (%d ships joined)." % count(tl, "joins ferry duty"))
    w("")

    text = "\n".join(out)
    if len(sys.argv) > 2:
        with open(sys.argv[2], "w", encoding="utf-8", newline="\r\n") as f:
            f.write(text + "\n")
    sys.stdout.write(text + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
