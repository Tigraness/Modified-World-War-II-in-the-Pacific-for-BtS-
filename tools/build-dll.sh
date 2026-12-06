#!/usr/bin/env bash
# Builds CvGameCoreDLL.dll from a Civ4 BtS source folder with the VC++ Toolkit 2003 under Wine.
# Usage: tools/build-dll.sh <source dir> <output dir> [jobs]
# Run tools/setup-wine.sh and tools/setup-toolchain.sh first.
# The result is <output dir>/CvGameCoreDLL.dll; compiler messages are in <output dir>.
set -uo pipefail
SRC=$(realpath "$1"); OUT=$(realpath -m "$2"); JOBS=${3:-$(nproc)}
mkdir -p "$OUT/obj"
SDK="${CIV4SDK:-$HOME/civ4sdk}"
TOOLKIT="$SDK/vctk2003" PSDK="$SDK/psdk" CIV4LIB="$SDK/lib"
COMPAT="$(dirname "$(realpath "$0")")/compat"   # stub sal.h, see the comment inside it

w() { echo "Z:${1//\//\\}"; }   # Linux path -> Wine path
export WINEPREFIX=${WINEPREFIX:-$HOME/.wine-civ4} WINEDEBUG=-all WINEDLLOVERRIDES=mscoree=
export WINEPATH="$(w "$TOOLKIT/bin");$(w "$PSDK/bin")"
export INCLUDE="$(w "$TOOLKIT/include");$(w "$PSDK/include");$(w "$COMPAT");$(w "$CIV4LIB/Boost-1.32.0/include");$(w "$CIV4LIB/Python24/include")"
export LIB="$(w "$TOOLKIT/lib");$(w "$PSDK/lib");$(w "$CIV4LIB/Boost-1.32.0/libs");$(w "$CIV4LIB/Python24/libs")"
# Wine needs a per-user runtime folder, or wineserver 9.0 crashes with "free(): invalid pointer".
[ -d "/run/user/$(id -u)" ] || { sudo mkdir -p "/run/user/$(id -u)" && sudo chown "$(id -u)" "/run/user/$(id -u)" && sudo chmod 700 "/run/user/$(id -u)"; }

# Release flags, taken from Nightinggale's Civ4 SDK makefile, minus /G7: Gaius's DLL was built
# without it (its code uses inc/imul where /G7 emits add/lea), and matching his flags lets
# tools/compare-dll.py line up our functions with his. Set EXTRA_CFLAGS=/G7 to put it back.
CFLAGS="/nologo /MD /O2 /Oy /Oi ${EXTRA_CFLAGS:-} /DWIN32 /D_WINDOWS /D_USRDLL /DCVGAMECOREDLL_EXPORTS /DNDEBUG /DFINAL_RELEASE /GR /Gy /W3 /EHsc /Gd /Gm-"
PCH="$(w "$OUT/obj/CvGameCoreDLL.pch")"
cd "$SRC"

echo "== precompiled header"
# Some source packs (DCM's included) leave out _precompile.cpp, so always use our own copy.
printf '#include "CvGameCoreDLL.h"\r\n' > "$OUT/_precompile.cpp"
wine cl.exe $CFLAGS /I"$(w "$SRC")" /YcCvGameCoreDLL.h /Fp"$PCH" /Fo"$(w "$OUT/obj/_precompile.obj")" /c "$(w "$OUT/_precompile.cpp")" > "$OUT/_precompile.log" 2>&1
grep -E 'error|warning C' "$OUT/_precompile.log"; [ -f "$OUT/obj/_precompile.obj" ] || { echo "precompiled header failed"; exit 1; }

echo "== compiling with $JOBS jobs"
export CFLAGS PCH OUT
ls *.cpp | grep -vE '^(_precompile|CvTextScreens)\.cpp$' | xargs -P "$JOBS" -I{} bash -c '
  f={}; o="$OUT/obj/${f%.cpp}.obj"
  wine cl.exe $CFLAGS /YuCvGameCoreDLL.h /Fp"$PCH" /Fo"Z:${o//\//\\}" /c "$f" > "$OUT/obj/${f%.cpp}.log" 2>&1
  [ -f "$o" ] || echo "FAILED: $f"'
cat "$OUT"/obj/*.log | grep -E ' error | warning C' | sort | uniq -c | sort -rn > "$OUT/diagnostics.txt"
echo "errors: $(grep -c ' error ' "$OUT/diagnostics.txt")   warnings: $(grep -c 'warning C' "$OUT/diagnostics.txt")"
ls *.cpp | grep -vE '^(_precompile|CvTextScreens)\.cpp$' | while read f; do [ -f "$OUT/obj/${f%.cpp}.obj" ] || { echo "missing objects, not linking"; exit 1; }; done || exit 1

echo "== linking"
RES=""
if [ -f CvGameCoreDLL.rc ]; then
  wine rc.exe /nologo /fo"$(w "$OUT/obj/CvGameCoreDLL.res")" CvGameCoreDLL.rc >/dev/null 2>&1 && RES="$(w "$OUT/obj/CvGameCoreDLL.res")"
fi
cd "$OUT/obj"
wine link.exe /nologo /DLL /SUBSYSTEM:WINDOWS /LARGEADDRESSAWARE /TLBID:1 /INCREMENTAL:NO /OPT:REF /OPT:ICF \
  /OUT:"$(w "$OUT/CvGameCoreDLL.dll")" *.obj $RES boost_python-vc71-mt-1_32.lib winmm.lib user32.lib > "$OUT/link.log" 2>&1
cat "$OUT/link.log"
[ -f "$OUT/CvGameCoreDLL.dll" ] && echo "BUILT $OUT/CvGameCoreDLL.dll" || { echo "link failed"; exit 1; }
