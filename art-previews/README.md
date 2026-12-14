# Zippo and 1945 landing art: stopped early (Dec 14 2026, ~17:07Z)

Stopped on Tigran's "Yes to both" (move this work to regular Claude Code). Nothing was committed or pushed. No button or unit art was made yet.

## Done (findings, checked on build-27 at 7891d6d)
- Sherman art: ART_DEF_UNIT_SHERMAN -> Art/Units/America/M4A3_Sherman/M4A3.nif + M4A3.kfm, one 256x256 DXT1 texture M4A3.dds (fScale 0.47). Button is the stock BtS Tank atlas (Tank.dds / Unit_Resource_Atlas.dds 4,11), which is not in the repo.
- Cannon fire comes from a text key in M4A3_MD_RangedStrike.kf: "Effect:EFFECT_WEAPON_PANZER_FIRE:EFFECT_WEAPON_PANZER_FIRE". A flame attack can be done by copying the folder and changing that key to a new flame effect in CIV4EffectInfos.xml (no nif editing; nif 20.0.0.4 has no block-size table, so a length-prefixed string can be rewritten). The mod has no flame-stream effect; the 2008 firespray_sfx.nif would have to come from CivFanatics.
- Zippo texture idea: soot-black muzzle on the barrel strip and a small orange flame emblem on the turret side (see sherman-m4a3-texture-2x.png for the UV layout).
- Mod button style: 64x64 DXT3, rounded frame from alpha (see stock-style-button-examples.png).
- The four 3-tier units today: MARINE_3 = 3x ART_DEF_UNIT_JAPANESE_ALT_INFANTRY (default unit; built by Japan, Netherlands and minors); NIPPONESE_3 = 3x ART_DEF_UNIT_NIPPONESE (Japan's INFANTRY_3); AMERICAN_NAVY_SEAL_3 = 3x ART_DEF_UNIT_US_MARINE; ANZAC_3 = 3x ART_DEF_UNIT_ANZAC. No UnitArtStyle overrides for any of them.
- Wiring note: the first UnitMeshGroup sets the button and is the figure shown with single-unit graphics, so the tank goes first and its new art define needs the unit's current button. For MARINE_3 (Japan plus others) the Japanese tank would be default and a UNIT_ARTSTYLE_DUTCH style override could give the Netherlands the LVT.
- Pedia discovery: Seabees (Naval Construction Battalions) with the Army CWS built the USMC flame Shermans (CB-H1, POA-CWS-H1); USMC designation was "M4A3R5". "M4A3R3 Zippo" is the popular name.

## Not done
- LVT(A)-1 and Type 3 Ka-Shi downloads: forums.civfanatics.com is blocked from the cloud session's shell. They need to be downloaded on the PC.
- Zippo button, Zippo texture, flame effect, landing-group art defines, previews.

## Tools
- tools/r3.py: 3/4-view software renderer for Civ4 nifs (needs nif.py from ../../plane-tools). Example: r3.render(r3.load(nif), yaw=35, pitch=30, ppu=6).
