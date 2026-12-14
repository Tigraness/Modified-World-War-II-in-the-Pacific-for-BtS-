# Build 27 notes (from Claude Duet memory, Dec 14 2026). "His words" are Tigran's.

## Build 27 list (closed at 7 items)
Rule (his words): "everything from now on goes into next build and keep the count".
1. Forts as AI targets + fort starvation + paratroopers value forts.
2. Kido Butai rethink (Saigon rally, Singapore+Batavia, then Midway+Yamato).
3. Quest fixes (fire easier, AI and human, remove Gaius' restrictions).
4. New India-China quest "The Road to Myitkyina" (between Guadalcanal and Philippines quests, benefits both sides).
5. Allies give Nationalist China one Oil (his words: "In the new build try to take care of Allies giving Nationalist China one Oil."). Implemented as: AI US/Commonwealth give 1 Oil while China is trade-linked. Result: 0 gifts in all 5 build-27 games (needs a look).
6. Yamato (his words: "make Yamato to wait for Kido Butai in Tokyo and join it. I was observing her dying in the opening turns").
7. US nuclear project (his words: "make USA interested in nuclear project. Find the way to beline for Nuclear Reactor from 1944 onwards even on experience of another tech. I don't want to give away nukes for free via event. If AI US will be able to build a nuclear bomber even in 1 out of 5 games -- thats a win"). Chain: Atomic Research Initiative -> Fission -> Atomic Bomb Design (+Mechanical Bombsights) -> Atomic Bomb; Atomic Research Complex (needs University); Nuclear Reactor (Fission + Uranium, gives Nuclear Fuel for UNIT_ATOMIC); Manhattan Project. US Uranium at (165,82) near Reno; DLL adds Reno mine from T72. Manhattan enables everyone's bombs; his answer "That's fine". His "Keep one bomber". Result: 0 US nuclear bombers by T120 (Manhattan done 3/5; US lacked Strategic Bombing, and in game 5 Fission).

## Quests (plan file build27-quests-plan.md in project files)
- 4 quests: Midway (deadline Jul 1 1942), Guadalcanal (start on Manila OR Singapore), Philippines (any 1 of 4 lost), Road to Myitkyina (start T50-60, deadline Aug 1 1944).
- Myitkyina: his words "Make Chinese rewards stronger and Japanese reward is 3 turn disorder of all Chinese cities during which they can lose defense bonus". Japan reward = setOccupationTimer(3) + changeDefenseDamage(100) on Nationalist China cities. Chinese choice: X-Force (4 veteran CHINESE_INFANTRY + 2 ARTILLERY at Kunming) or 14th Air Force (3 P40 at Kunming + Chinese city defenses restored). Quest builds a Ledo Road (22,67)(23,67)(24,67)(25,66)(26,66) on Allied capture of Myitkyina (27,66). His note: Burma Road lets Allies trade with China after Hong Kong and Fuzhou fall; once lost, trade stops with no scripts.

## Forts as military targets
- His words: treat forts as cities for military purposes; AI attacks them, especially undefended; isolated fort defenders starve like cities. Caveat: empty forts or planes-only forts; "AI should really utilize Paratroopers for those remote forts". Airstrip invisible resource: TABLED. Player-built forts valued the same as map forts.
- Plan built: fort starvation (cut off from capital, grace 2, 5 dmg/turn to 50%, no heal, Box Defense exempt); AI_paradrop scores enemy forts; land units take empty forts within 3 tiles, attack defended ones on good odds, anti-flip-flop.

## Kido Butai (his words)
"Instead of waiting for transports in Tokyo let them wait near Batavia pameling both Batavia and Singapore. Tell 5 transports find Kido Butai near Batavia Singapore region. Some cruisers can join them there. Once Batavia and Singapore are captured Midway becomes target. Then another Victory city. Yamato can join them for Midway."
- Build 27 games: KB rallied Saigon by T26, bombarded Singapore/Batavia without landing, then waited ~30 turns in Tokyo for transport Brasil Maru, which stayed in Saigon in all 5 games.
- 27b (88de702): cause = Midway phase moved home port to Tokyo at T60 while loaded Brasil Maru waited in Saigon for escort. Fix: Saigon rally; Yamato keeps 3 escorts (his words: keep at least 3 escorts with Yamato at all times, ideally cruiser, destroyer, escort carrier).
- 27c (7891d6d), his design: Tokyo rendezvous at start; Yamato + some Home Waters ships join TF1; the whole TF sails to Saigon (no waiting for transports), picks up ordinary transports there; Yamato bombards Singapore/Batavia with it; then Midway. Tokyo joiners: Yamato, Hosho, Kitakami, Oi, 13 and 27 Kuchikukantai. Stay home: Nagato, Mutsu, Ise, Hyuga, Fuso, Yamashiro, Kinu, Shoho, Zuiho, Taiyo. Up to 3 ordinary transports within 10 tiles of Saigon.

## Runs
- Build 27 games 1-5 (seeds 1-5, T22-T120): clean, no Python errors; results in autorun-db/builds/build-27.md.
- Long game seed 6 (build 27 ebd9edc): hung at T169 (AI US transport loop at San Francisco). See HANDOFF.md item 1 (patch 27d).
