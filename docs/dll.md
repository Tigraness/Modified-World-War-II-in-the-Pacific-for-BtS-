# The game DLL

`Assets/CvGameCoreDLL.dll` is built from `CvGameCoreDLL/`: stock 3.19, Dale's Combat Mod 2.6 and the mod's own WW2 code.
Which file does what: `docs/knowledge-base/code-map.md`. Only Visual C++ 7.1 (2003 toolkit) works with the BtS engine.

## Building on the PC (Windows)
- `bash tools/build-dll-windows.sh CvGameCoreDLL <out>`; the comments at its top list what it needs. Close Civ4 first.

## Building (cloud, Linux)
- `tools/setup-wine.sh`: Ubuntu's wine 9.0. It only crashed ("free(): invalid pointer")
  because /run/user/<uid> was missing; the script creates it. dl.winehq.org and
  forums.civfanatics.com are blocked from the cloud; SourceForge and GitHub clones work.
- `tools/setup-toolchain.sh`: VC++ Toolkit 2003 + Windows SDK (unpacked from the
  SourceForge Civ4 SDK installer), Boost 1.32 and Python 2.4, into ~/civ4sdk.
- `tools/compat/sal.h`: empty SAL macros so VC 7.1 can read the newer SDK headers.
- `tools/build-dll.sh CvGameCoreDLL <out>`: Release build, about 1-2 minutes.
- `CvGameCoreDLL/` began on branch dcm-2.6-rebuild as stock 3.19 source + DCM 2.6's 13 changed
  files, each committed unmodified; the mod's own code (search "WW2") was added on top.

## DCM 2.6 and the mod's XML
- Missions, interface modes, game options and player options are matched to the DLL's enums by
  position in the XML, not by name. After any enum change, diff the XML order against CvEnums.h.
- The mod carries DCM 2.6's CIV4GameOptionInfos/CIV4PlayerOptionInfos; maps must list
  Option=GAMEOPTION_DCM_AIRBOMBING and GAMEOPTION_DCM_RANGE_BOMBARD.
- Bombing-rule percentages are WW2_* defines in Assets/XML/GlobalDefinesAlt.xml, read through
  getWW2Define() at the top of CvUnit.cpp. Rule text lives in Civ4GameText_WW2_Plus.xml.
- "Complete List of New Features.txt" (repo root) lists every rule; keep it current.

## History
- Until build 1 the mod used the original author's DLL (Gaius Octavius, built 2011-06-24): Unofficial 3.19 Patch v1.20 plus
  an older Dale's Combat Mod with his own changes. That DLL had the strategic-bombing bug that could block all building in
  a civ, so it was rebuilt from DCM 2.6 and his rules were written again.
- He never released that C++ source. Searched Dec 2026: all 40 pages of the CivFanatics thread, his six resources, and the
  user's own posts and messages. Don't repeat that search.
