#!/usr/bin/env bash
# Installs WineHQ stable with 32-bit support on Ubuntu 24.04 (noble) cloud VMs.
# Ubuntu's own wine 9.0 crashes at startup there, so this uses the WineHQ build.
set -euo pipefail

if wine --version 2>/dev/null | grep -q '^wine-1[1-9]'; then
  echo "Wine already installed: $(wine --version)"; exit 0
fi

sudo dpkg --add-architecture i386
sudo mkdir -pm755 /etc/apt/keyrings
curl -fsSL https://dl.winehq.org/wine-builds/winehq.key \
  | sudo gpg --dearmor --yes -o /etc/apt/keyrings/winehq-archive.key
sudo curl -fsSL -o /etc/apt/sources.list.d/winehq-noble.sources \
  https://dl.winehq.org/wine-builds/ubuntu/dists/noble/winehq-noble.sources
sudo apt-get update -qq
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --install-recommends winehq-stable

export WINEPREFIX="${WINEPREFIX:-$HOME/.wine-civ4}" WINEDEBUG=-all
wineboot -i >/dev/null 2>&1
wine cmd /c "echo Wine ready" 2>/dev/null
wine --version
