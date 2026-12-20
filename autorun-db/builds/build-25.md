# Build 25 (branch build-25, 579fc75; Dec 13)
Changed (12 items, see ../build25-plan.md): Allied TFs early (carrier air cover, fighters called aboard); supply log fix + US corp report; Japan TF wait limit 15 turns + troop pickup; Dutch keep one of each corp resource; Manila push to T40; Kido Butai TF1 to Batavia (fallback T60); Japan opening draft/airlift to T32; all airlifts logged; T22 block check; nearby-target rule (all AI); Japanese veterans home to upgrade; US landing troops in staging ports. Map unchanged.
Runs: seeds 1-5 to T120 (Jan 1946), in progress on PC from 12:20 local.
- Seed 1 ("2026-12-13 1220 T22-T120"): done, 976 s (~9.5 s/turn), no Python errors. Manila US all game (troops adjacent, defenses 0 on T23-28, no capture). Batavia Dutch all game. Kido Butai TF1 formed T23 (13 warships, 3 transports with 2 of 3 troops, 18 planes, "0 fighters" count looks wrong), lost all 3 transports T24-25, waited in Tokyo, disbanded T54. First US TF T80 (Saipan via Wake); first Commonwealth TF T80 (Okinawa from Singapore). Soviets took Harbin T113 (Pyongyang T110, Nunkiang T113). US took Kwajalein T90, Saipan T93, Iwo Jima T97; Tokyo US T115, Japan retook T117. Japan took Chungking T88. Guadalcanal Japan T23, US T61. Airlifts: Japan 93 (Wuhan 27, Rabaul 26), US 72 (Wake 24, Iwo Jima 15). TFs formed: US 1, Commonwealth 2, Japan 3 (took Weipa T70). Opening draft: 10 drafts flown to Palembang, Makassar, Koepang, Amboina. No stall or loop.
- Seed 2: game exe crashed while loading (12:37, access violation in Civ4BeyondSword.exe, not the DLL, 1 s after window restore); no turns played; rerun after game 5.
- Seed 3: running from 12:38.
Start map facts (Dec 13): the 5 Navigation 1 transports start at (47,64) x2 off Formosa with Kongo, Haruna, Jintsu and Kure 1 + Sasebo Combined SNLF; Osaka (63,76); (78,48) by Truk with Kashima and Maizuru 2 SNLF; (93,56) near Wake with Tatsuta, Tenryu, Yubari and 51st Guards Force SNLF. Kido Butai starts at (123,70).

## All 5 games done (PC report 18:51Z Dec 13)
- Seeds 1, 3 = build 25 (579fc75); seeds 2, 4, 5 = 25b (bbea020). No crashes or stalls in 25b, PythonErr empty, windowed mode worked, FullScreen restored. ~9.5-10.3 s/turn.
- Manila fell 1 of 5 (seed 5, T57). Target was 4 of 5.
- Batavia: Japanese at some point in 3 of 5 (seed 2 T44, seed 3 T104, seed 4 T66); held at T120 only in seed 3.
- Fast transports: lost by T25 (seeds 2, 4) or sailed with 1 (seed 5); Batavia opening never ran as designed. Save carries its own transports (named "Transport").
- BUG (25b): TF1 sat idle in port ~45-50 turns in seeds 2 and 4 with 1 of 4 troops; after "not ready after 31 turns ... stays together in port" the wait counter restarts. Not a code loop (speed normal).
- First US TF: T80, T110, none in seeds 3 and 5. First CW TF T68-95.
- Soviets took Harbin in 4 of 5 (T111-114).
- Kate-ashore-for-fighter works (fighter count rises).
