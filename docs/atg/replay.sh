#!/usr/bin/env bash
# Read-only replay for the pinned workspace. Requires Python 3.11+, C++17 and
# the trusted historical archive (including its original scripts and release).
set -euo pipefail
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
archive=$(realpath ../ogi-phylo-results)
binary="$archive/topology-certify.lD1gEaw1/release/larch3"
panel="$archive/topology-native-port.XbBPZMJT"
proposals="$archive/atg-residue.gleyu9KM"
export PYTHONDONTWRITEBYTECODE=1
python3 -c 'import sys; sys.exit(0 if __debug__ else "Enable Python assertions")'
printf '%s  %s\n' 7fdf260da3d87e74702f7ced561ac21c41fce3090cd184c8f01a0ca312aae93c "$binary" | sha256sum -c -
g++ -std=c++17 -O3 -Wall -Wextra -Wpedantic docs/atg/check_shells.cpp -o "$work/check-shells"
python3 -B docs/atg/exchange.py --check "$work/check-shells" | tee "$work/exchange"
grep -q 'total=52738$' "$work/exchange"
for folder in "$panel"/panel-private-qualified/{d{1..10},startmat} \
              "$panel/panel-literal-repaired/startmat-witness" \
              "$proposals"/d{1,3,4,7,8}-discover "$proposals"/d{1,3,7}-selected
do
    echo "$folder"
    (cd "$folder" && "$binary" --workers 1 --script-mode submission --script verify.l3) > "$work/receipt"
    grep '^topology_verify S status=verified stop=none accepted=1 .*lower_available=1 upper_available=1 ' "$work/receipt"
done
python3 -B docs/atg/incidence.py
python3 -B docs/atg/incidence_audit.py
python3 -B docs/atg/residue.py --panel --historical
python3 -B docs/atg/edge-screen.py
python3 -B docs/atg/spectral_probe.py "$archive"
for pair in cut_basis.py:cut-basis.txt scored_basis.py:scored-basis.txt exterior_width.py:exterior_width.tsv sparse_replay.py:sparse_replay.tsv
do
    python3 -B "docs/atg/${pair%:*}" > "$work/replay"
    diff -u "docs/atg/${pair#*:}" "$work/replay"
    echo "Matched ${pair#*:}"
done
echo 'Core replay passed'
