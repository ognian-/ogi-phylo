#!/usr/bin/env bash
# NEW_DIR [RESULTS_ROOT]. A serial d10 audit, including the B24 transfer
# premises, the B24-full radius-two exclusion and the RF-3 anchor.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
mkdir -- "$1"
out=$(realpath -e -- "$1")
pub="$here/../../publication"
source19="$root/larch3-A19-B19.eMcgLgLA"
source23="$root/larch3-A23-B23.7YViPMG3"
source24="$root/larch3-A24-B24.zSsgzIxi"
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$source19" && sha256sum --check)
awk -F'\t' '$1=="wave/restricted.tsv" {print $2 "  " $1}' "$pub/A23-B23/b23-pins.tsv" |
    (cd "$source23/enrichment" && sha256sum --check)
awk -F'\t' '$1=="full/restricted.tsv" {print $2 "  " $1}' "$pub/A24-B24/b24-pins.tsv" |
    (cd "$source24/enrichment" && sha256sum --check)
(cd "$source24" && sha256sum --quiet --check "$pub/A24-B24/d10-distance-pins.sha256")
obs="$source19/enrichment/obs.txt"
old="$source23/enrichment/wave/restricted.tsv"
older=$(awk -F'\t' '$1=="wave"{print $3}' "$pub/A23-B23/b23-wave-counts.tsv")
grammar="$source24/enrichment/full/restricted.tsv"
total=$(awk -F'\t' '$1=="full"{print $7}' "$pub/A24-B24/b24-counts.tsv")
cut=$(awk 'NR==2{print $2}' "$source24/distance/mandatory.tsv")
awk -F'\t' -v mask="$cut" 'BEGIN{OFS="\t";print "state","mask","inside"} $2==mask{print $1,$2,$3}' "$old" >"$out/old-cut.tsv"
build_check() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
build_check b22_distance_adjacent adjacent
build_check b25_distance_adjacent cached
build_check b21_distance_expand expand
build_check b20_distance check
build_check b20_distance_pair pair
build_check b20_distance_volume volume
build_check b23_distance_rf rf
build_check b24_distance_select select
build_check b24_distance_overlap overlap
build_check b25_distance_transfer transfer
count() { tail -n1 "$1" | cut -f3; }
dA="$source24/distance/1000-10.tsv"
dB="$source24/distance/2000-14.tsv"
anchor="$out/2000-22.tsv"
gA="$out/graft-A.tsv"
gB="$out/graft-B.tsv"

# Compare the cached window pass with the independently priced B22 sweep
# on the smaller historical language, including both shapes.
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$here/b23_distance_sankoff.py" "$out/rf" "$out/sankoff.tsv" >"$out/sankoff.log" 2>&1
ctrl="$out/control"
mkdir "$ctrl"
m=$(count "$dA")
"$out/expand" "$obs" "$dA" "$m" "$ctrl/raw.tsv" >"$ctrl/expanded.tsv"
"$out/adjacent" "$obs" "$ctrl/raw.tsv" "$m" "$ctrl/plain-shapes.tsv" >"$ctrl/plain.tsv" 2>"$ctrl/plain.log"
"$out/check" "$obs" "$ctrl/raw.tsv" "$m" "$ctrl" 2>"$ctrl/envelope.log"
rm "$ctrl/raw.tsv"
"$out/cached" "$obs" "$ctrl" >"$ctrl/cached.tsv" 2>"$ctrl/cached.log"
rm "$ctrl/cache.bin"

# cache.bin never crosses a replay. It contains the audited state order,
# the canonical exteriors, both projected domains and every raw product.
full="$out/full"
mkdir "$full"
time "$out/expand" "$obs" "$grammar" "$total" "$full/raw.tsv" >"$full/expanded.tsv"
(cd "$full" && sha256sum raw.tsv >raw.sha256)
time "$out/check" "$obs" "$full/raw.tsv" "$total" "$full" 2>"$full/envelope.log"
rm "$full/raw.tsv"
time "$out/pair" "$full" 2>"$full/pair.log"
time "$out/volume" "$full" "$total" >"$full/volume.tsv"
time "$out/cached" "$obs" "$full" >"$full/adjacent.tsv" 2>"$full/adjacent.log"
rm "$full/cache.bin"

for capacity in 14 16 22; do
    "$out/select" "$grammar" "$total" 2000 "$capacity" "$out/2000-$capacity.tsv" >"$out/2000-$capacity-selection.tsv"
done
time "$out/rf" "$obs" "$anchor" "$(count "$anchor")" 0 629 >"$out/2000-22-rf.tsv" 2>"$out/2000-22.log"
python3 -B "$here/b25_distance_splice.py" "$out" "$source24/distance" "$cut"
python3 -B "$here/b25_distance_cuts.py" "$out" "$source24/distance" "$cut"
time "$out/transfer" "$obs" "$cut" "$anchor" "$(count "$anchor")" "$dA" "$(count "$dA")" "$gA" "$(count "$gA")" \
    "$dB" "$(count "$dB")" "$gB" "$(count "$gB")" >"$out/transfer.tsv" 2>"$out/transfer.log"
# The B24 binary labels its inputs B22 and B23. The report translates
# these positional headings to the actual arguments B23 and B24.
time "$out/overlap" "$old" "$older" "$grammar" "$total" "$out/baseline.tsv" \
    A "$dA" "$(count "$dA")" B "$dB" "$(count "$dB")" \
    graft-A "$gA" "$(count "$gA")" graft-B "$gB" "$(count "$gB")" \
    anchor "$anchor" "$(count "$anchor")" >"$out/overlap.tsv"
python3 -B "$here/b25_distance_report.py" "$out"
sed 's@  distance/@  @' "$pub/A25-B25/d10-distance-pins.sha256" | (cd "$out" && sha256sum --quiet --check)
cmp "$pub/A25-B25/d10-distance-pins.sha256" "$out/d10-distance-pins.sha256"
