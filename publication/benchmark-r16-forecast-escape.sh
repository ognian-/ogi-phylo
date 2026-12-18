#!/usr/bin/env bash
# Iterate using earlier escaped covers. Keep the 280-row universe fixed
# to isolate the price effect. Exclude the all-row fit from the inputs.
set -euo pipefail
export LC_ALL=C
(( $# >= 4 )) || { echo 'usage: escape D1_ROOT CPU NEW_DIR ARM...' >&2; exit 1; }
d=$(realpath -e -- "$1")
taskset -cp "$2" $$ >/dev/null
mkdir -- "$3"
cd -- "$3"
shift 3
probes=()
for arm;do
    [[ $arm != all ]]
    (cd -- "$d/$arm";sha256sum --quiet -c SHA256SUMS)
    probes+=("$d/$arm/run/HISTORY.tsv")
done
cp "$d/union"/{BATCH.tsv,OLD.tsv,offers.tsv,catalog.sha256,inputs.sha256,all.txt,original.tsv} .
sha256sum --quiet -c catalog.sha256 inputs.sha256
"$d/nominate" OLD.tsv BATCH.tsv "${probes[@]}"
for f in direct next joint near spectral attack-{joint,spectral,near};do
    cmp "$f.txt" "$d/union/$f.txt"
done
sha256sum -- "$d/nominate" "${probes[@]}" *.txt *.tsv > choices.sha256
sha256sum --quiet -c choices.sha256
date -u > freeze.utc
