# Send-off note: thread "Build 37 patches: V-J China setup for a human Mao" (2 Jan 2027, ~19:20 UTC)

Thread cmsg_01HPj9rH6c5RHrz4wC52Jp3nCcr9Sm8bHAgFMxfWV4jwUZ, task uaf92ef5c39a31a4f71507df3500fe8b2. Near 200K tokens: next work
needs a fresh thread. Everything below is pushed to build-37 (top 650767d9; DLL 564ecf49bcec05eef136e9a202ca1fde9f1dd6f6) and
untested in the game. Details: build-37-note.md, sections "V-J China setup for a human Mao" and "Three Alls, Paranoid...".

Done: 5 V-J changes for Mao (WW2Map1946.chinas1946: Flak per city, Yantai Fortifications + fortified Jingbei, Yantai tile culture,
hill Forts 36,80 and 47,78); KMT plane demobilization (WW2Surrender.kmtDemobilizes); '41/'43 capture added then reverted (only '45);
WW2_Pillage.log; Three Alls AI (CvUnitAI ww2ThreeAllsPillage / ww2ThreeAllsRaid); Paranoid known-tech 25% (CvTeam::getResearchCost);
Christmas Island Fort + British Laborer (map + onGameStart); road 17,74; civil war bar CCP; HMS Ramillies. autorun-db map 6a6f17ea.

NOT STARTED (his ask 19:14Z, relayed): full diplomacy reset at V-J when the game goes on. His words: "make a complete diplo reset if
game continues after VJ, all game related offences are forgiven and new scripted ones are set like with a new game, this includes
worst enemies. As a reference take 1946 attitudes between Leaders (not citizens), even if VJ comes 1945 or 1947. MaCArthur must hate
Maos guts, why is he please with him? Keep -2 you nuked us for any civ that got nuked or plagued. Roosevelt represents Truman".
Starting points found (not analysed):
- WW2Surrender.py ~600-620 (forgetWar): already clears negative AttitudeExtra and some memories (MEMORY_NUKED_US etc.) vs Japan
  at V-J. The new reset generalises it to every pair, keeping MEMORY_NUKED_US (and the plague equivalent, if any; check WW2Plague /
  CvWW2Plague for a memory) for victims.
- Start attitudes are scripted with AI_setAttitudeExtra / AI_changeAttitudeExtra (WW2Vichy.py 150-157, 551-552); grep for the
  game-start attitude setup in CvWWIIEventManager.onGameStart. Features list line ~788: Japan and USSR lifelong worst enemies (DLL).
- MacArthur pleased with Mao: not checked. Look at shared-war and same-team attitude (PRC's team vs America), AI_getAttitudeVal
  parts, and the worst-enemy rules. Answer him in one line first.
- Watch the permanent war/peace setup (setPermanentWarPeace) and today's AI war-plan drop after V-J (CvTeamAI::AI_doWar).
