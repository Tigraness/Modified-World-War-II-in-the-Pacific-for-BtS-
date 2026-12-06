#!/bin/sh
# Regenerates docs/knowledge-base/data/ from the mod files. Run from anywhere:
#   sh tools/kb/make_data.sh
set -e
K=$(cd "$(dirname "$0")" && pwd); R=$(cd "$K/../.." && pwd); D="$R/docs/knowledge-base/data"
mkdir -p "$D"
P="python3 -I"
$P "$K/tables.py" units  > "$D/units.txt"
$P "$K/tables.py" bld    > "$D/buildings.txt"
for w in civ religion tech civic promo bonus corp proj trait speed; do echo "=== $w"; $P "$K/tables.py" $w 2>/dev/null; done > "$D/rules-misc.txt"
$P "$K/trig.py" > "$D/event-triggers.txt"
$P "$K/ev.py" EVENT_ > "$D/events.txt"
$P "$K/text.py" "$R"/Assets/XML/Text/*.xml > "$D/game-text-english.txt"
n=$(grep -n '^def canTriggerAtomTest' "$R/Assets/Python/EntryPoints/CvRandomEventInterface.PY" | cut -d: -f1)
tr -d '\r' < "$R/Assets/Python/EntryPoints/CvRandomEventInterface.PY" | tail -n +$n > /tmp/ww2events.py
$P "$K/summ.py" /tmp/ww2events.py > "$D/event-scripts-summary.txt"
for m in "WWII in the Pacific" "Chinese Civil War"; do $P "$K/map.py" "$R/PrivateMaps/$m.CivBeyondSwordWBSave" > "$D/map-$(echo $m | tr ' ' '-').txt"; done
echo "done: $D"
