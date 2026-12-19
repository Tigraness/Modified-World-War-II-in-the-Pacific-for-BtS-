#!/usr/bin/env bash
# Downloads everything needed to compile the Civ4 DLL into ~/civ4sdk (override with CIV4SDK):
#   vctk2003/  Microsoft Visual C++ Toolkit 2003, the compiler the BtS engine requires
#   psdk/      the Windows SDK headers and libraries
#   lib/       Boost 1.32 and Python 2.4, the libraries the game itself ships with
# Run tools/setup-wine.sh first.
set -euo pipefail
SDK="${CIV4SDK:-$HOME/civ4sdk}"
mkdir -p "$SDK"

command -v innoextract >/dev/null || sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq innoextract

# The toolkit is no longer offered by Microsoft. The Civ4 modding community's installer on
# SourceForge bundles it with the Windows SDK; innoextract unpacks it without running it.
if [ ! -f "$SDK/vctk2003/bin/cl.exe" ]; then
  tmp=$(mktemp -d)
  curl -fsSL --retry 3 -o "$tmp/installer.exe" \
    "https://sourceforge.net/projects/beyond-the-sword-sdk/files/Install%20Civ4%20Microsoft%20Windows%20SDK%20Visual%20C%20Toolkit.exe/download"
  (cd "$tmp" && innoextract -s installer.exe)
  rm -rf "$SDK/vctk2003" "$SDK/psdk"
  mv "$tmp/app/Microsoft Visual C++ Toolkit 2003" "$SDK/vctk2003"
  mv "$tmp/app/WindowsSDK" "$SDK/psdk"
  rm -rf "$tmp"
fi

# Boost 1.32 and Python 2.4 headers and import libraries, as shipped in the game's own
# CvGameCoreDLL folder. Taken from a public copy of the BtS SDK on GitHub.
if [ ! -f "$SDK/lib/Boost-1.32.0/libs/boost_python-vc71-mt-1_32.lib" ]; then
  tmp=$(mktemp -d)
  git clone -q --depth 1 https://github.com/dguenms/beyond-the-sword-sdk "$tmp/sdk"
  mkdir -p "$SDK/lib"
  rm -rf "$SDK/lib/Boost-1.32.0" "$SDK/lib/Python24"
  mv "$tmp/sdk/CvGameCoreDLL/Boost-1.32.0" "$tmp/sdk/CvGameCoreDLL/Python24" "$SDK/lib/"
  rm -rf "$tmp"
fi

echo "Toolchain ready in $SDK"
