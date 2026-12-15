#!/usr/bin/env bash
# Builds CvGameCoreDLL.dll on Windows (Git Bash) with the Civ4 SDK installer's VC++ Toolkit 2003.
# Same flags as tools/build-dll.sh (the cloud/Wine build). Usage: tools/build-dll-windows.sh <source dir> <output dir> [jobs]
# Needs: C:\Program Files (x86)\Civ4SDK (from "Install Civ4 SDK VC Toolkit.exe") and Boost-1.32.0 + Python24
# in $CIV4LIB (default C:\Downloads\civ4sdk\lib, from github.com/dguenms/beyond-the-sword-sdk).
set -uo pipefail
export MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
SRC=$(cd "$1" && pwd -W); mkdir -p "$2/obj"; OUT=$(cd "$2" && pwd -W); JOBS=${3:-$(nproc)}
SDKW="${CIV4SDKW:-C:/Program Files (x86)/Civ4SDK}"; LIBW="${CIV4LIB:-C:/Downloads/civ4sdk/lib}"
TK="$SDKW/Microsoft Visual C++ Toolkit 2003"; PSDK="$SDKW/WindowsSDK"
COMPAT=$(cd "$(dirname "$0")/compat" && pwd -W)
export PATH="$(cygpath -u "$TK/bin"):$(cygpath -u "$PSDK/bin"):$PATH"
export INCLUDE="$TK/include;$PSDK/include;$COMPAT;$LIBW/Boost-1.32.0/include;$LIBW/Python24/include"
export LIB="$TK/lib;$PSDK/lib;$LIBW/Boost-1.32.0/libs;$LIBW/Python24/libs"
CFLAGS="/nologo /MD /O2 /Oy /Oi /G7 /DWIN32 /D_WINDOWS /D_USRDLL /DCVGAMECOREDLL_EXPORTS /DNDEBUG /DFINAL_RELEASE /GR /Gy /W3 /EHsc /Gd /Gm-"
PCH="$OUT/obj/CvGameCoreDLL.pch"
cd "$SRC"
echo "== precompiled header"
printf '#include "CvGameCoreDLL.h"\r\n' > "$OUT/_precompile.cpp"
cl.exe $CFLAGS /I"$SRC" /YcCvGameCoreDLL.h /Fp"$PCH" /Fo"$OUT/obj/_precompile.obj" /c "$OUT/_precompile.cpp" > "$OUT/_precompile.log" 2>&1
grep -E 'error|warning C' "$OUT/_precompile.log"; [ -f "$OUT/obj/_precompile.obj" ] || { echo "precompiled header failed"; cat "$OUT/_precompile.log"; exit 1; }
echo "== compiling with $JOBS jobs"
export CFLAGS PCH OUT
ls *.cpp | grep -vE '^(_precompile|CvTextScreens)\.cpp$' | xargs -P "$JOBS" -I{} bash -c '
  f={}; o="$OUT/obj/${f%.cpp}.obj"; rm -f "$o"
  cl.exe $CFLAGS /YuCvGameCoreDLL.h /Fp"$PCH" /Fo"$o" /c "$f" > "$OUT/obj/${f%.cpp}.log" 2>&1
  [ -f "$o" ] || echo "FAILED: $f"'
cat "$OUT"/obj/*.log | grep -E ' error | warning C' | sort | uniq -c | sort -rn > "$OUT/diagnostics.txt"
echo "errors: $(grep -c ' error ' "$OUT/diagnostics.txt")   warnings: $(grep -c 'warning C' "$OUT/diagnostics.txt")"
for f in $(ls *.cpp | grep -vE '^(_precompile|CvTextScreens)\.cpp$'); do [ -f "$OUT/obj/${f%.cpp}.obj" ] || { echo "missing objects, not linking"; exit 1; }; done
echo "== linking"
RES=""
if [ -f CvGameCoreDLL.rc ]; then rc.exe /nologo /fo"$OUT/obj/CvGameCoreDLL.res" CvGameCoreDLL.rc >/dev/null 2>&1 && RES="$OUT/obj/CvGameCoreDLL.res"; fi
cd "$OUT/obj"
link.exe /nologo /DLL /SUBSYSTEM:WINDOWS /LARGEADDRESSAWARE /TLBID:1 /INCREMENTAL:NO /OPT:REF /OPT:ICF \
  /OUT:"$OUT/CvGameCoreDLL.dll" *.obj $RES boost_python-vc71-mt-1_32.lib winmm.lib user32.lib > "$OUT/link.log" 2>&1
cat "$OUT/link.log"
[ -f "$OUT/CvGameCoreDLL.dll" ] && echo "BUILT $OUT/CvGameCoreDLL.dll" || { echo "link failed"; exit 1; }
