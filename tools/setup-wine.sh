#!/usr/bin/env bash
# Installs Wine with 32-bit support on Ubuntu 24.04 (noble) cloud VMs and makes it start.
#
# Ubuntu's own wine 9.0 used to crash at startup here with "free(): invalid pointer".
# The cause: wineserver keeps its socket under /run/user/<uid>. The cloud VM has no such
# folder, and wine 9.0's fallback code for that case frees memory it never allocated.
# Creating the folder avoids the broken fallback. (WineHQ's own packages also work, but
# dl.winehq.org is not always reachable from the cloud, while the Ubuntu archive is.)
set -euo pipefail

RUNDIR="/run/user/$(id -u)"
if [ ! -d "$RUNDIR" ]; then
  sudo mkdir -p "$RUNDIR" && sudo chown "$(id -u)" "$RUNDIR" && sudo chmod 700 "$RUNDIR"
fi

if ! command -v wine >/dev/null; then
  sudo dpkg --add-architecture i386
  sudo apt-get update -qq
  sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq wine wine32:i386 wine64
fi

export WINEPREFIX="${WINEPREFIX:-$HOME/.wine-civ4}" WINEDEBUG=-all
wineboot -i >/dev/null 2>&1
wine cmd /c "echo Wine ready" 2>/dev/null
wine --version
