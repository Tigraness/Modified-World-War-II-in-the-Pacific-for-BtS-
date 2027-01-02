# Send-off note: Build 37 patches thread (2 Jan 2027, about 17:50 UTC)

Thread "Build 37 patches: decimal hammers" (task u49283bef295e506e956828839dfe0945). Everything below is pushed to build-37
(last commit of this thread: d78aa234; DLL 3ea14316ad247c777b100fc823b268027396e008). Nothing is tested in a game unless said.

Done in this thread, newest first:
- Civil war autorun bugs: CvUnit::canNukeAt refuses computer bombs whose blast reaches barbarian-owned land (Lhasa, T153);
  CvTeamAI::AI_doWar drops, after isWW2JapanDefeated, war plans against teams it cannot declare war on (every team pair is
  setPermanentWarPeace in CvWWIIEventManager), so the Soviet stack in Pyongyang (140 units, T134-T210) is no longer held.
  Open: whether those units then spread out; the crowding code only costs gold. Next civil war run shows it.
- Chinese civil war bar (WW2ScoreBar.py): replaces the Axis/Allies bar once TAG_MAP1946 is set; CPP (7) left, KMT (3) right.
- Philippine decision for a human America (EVENTTRIGGER_PH_DECISION): open city (divisions to Bataan 48,56, full fortify,
  no surrender) or fight (Manila disorder 3 turns, no airlifts into Manila/Aparri/Leyte/Davao for 10 turns, his "10 turns").
  Jungle on 48,56; malaria 15% (his "Make it 15%"); Jungle Pedia with the Java/Burma/New Guinea saying.
- One airlift a turn per human team (CvTeam m_iWW2HumanAirliftTurn, team save flag 2).
- Midway first only for US task forces with air cover for Midway.
- Game 1 analysis: autorun-db builds/build-37-game1-analysis.md.
- Earlier: decimal hammers + carry, half culture, vassal bases and handback, Bangalore/Pondicherry moves, bank Rice French only,
  Midway first, GG 60 (see build-37-note.md).

Standing rules: see build-37-note.md and the main chat memory. Loop guard stops (HMS Ramillies/Anson, SBDs, KMT infantry) seen
in the civil war run are cheap (4 tries each) and were left alone.
