#!/usr/bin/env bash
# NEW_DIR [RESULTS_ROOT]. The signed B23 wave and B22 full grammars
# share a tip order and observation matrix.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
mkdir -- "$1"
out=$(realpath -e -- "$1")
pub="$here/../../publication"
source19="$root/larch3-A19-B19.eMcgLgLA"
source22="$root/larch3-A22-B22.UlN4aieW"
source23="$root/larch3-A23-B23.7YViPMG3"
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$source19" && sha256sum --check)
awk -F'\t' '$1=="full/restricted.tsv" {print $2 "  " $1}' "$pub/A22-B22/b22-pins.tsv" |
    (cd "$source22/enrichment" && sha256sum --check)
awk -F'\t' '$1=="wave/restricted.tsv" {print $2 "  " $1}' "$pub/A23-B23/b23-pins.tsv" |
    (cd "$source23/enrichment" && sha256sum --check)
obs="$source19/enrichment/obs.txt"
old="$source22/enrichment/full/restricted.tsv"
older=$(awk -F'\t' '$1=="full"{print $3}' "$pub/A22-B22/b22-counts.tsv")
grammar="$source23/enrichment/wave/restricted.tsv"
total=$(awk -F'\t' '$1=="wave"{print $3}' "$pub/A23-B23/b23-wave-counts.tsv")
build_check() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
build_check b22_distance_adjacent adjacent
build_check b21_distance_expand expand
build_check b20_distance check
build_check b20_distance_pair pair
build_check b20_distance_volume volume
build_check b23_distance_rf rf
build_check b24_distance_select select
build_check b24_distance_overlap overlap
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$here/b23_distance_sankoff.py" "$out/rf" "$out/sankoff.tsv" >"$out/sankoff.log" 2>&1
full="$out/full"
mkdir "$full"
time "$out/expand" "$obs" "$grammar" "$total" "$full/raw.tsv" >"$full/expanded.tsv"
time "$out/adjacent" "$obs" "$full/raw.tsv" "$total" "$full/shapes.tsv" >"$full/adjacent.tsv" 2>"$full/adjacent.log"
(cd "$full" && sha256sum raw.tsv >raw.sha256)
time "$out/check" "$obs" "$full/raw.tsv" "$total" "$full" 2>"$full/envelope.log"
rm "$full/raw.tsv"
time "$out/pair" "$full" 2>"$full/pair.log"
time "$out/volume" "$full" "$total" >"$full/volume.tsv"
rm "$full/cache.bin"
readarray -t panels < <(tail -n +2 "$pub/A24-B24/d10-distance-rf.tsv" | cut -f1)
audit=()
for k in "${panels[@]}"; do
    "$out/select" "$grammar" "$total" "${k%-*}" "${k#*-}" "$out/$k.tsv" >"$out/$k-selection.tsv"
    n=$(tail -n1 "$out/$k-selection.tsv" | cut -f3)
    time "$out/rf" "$obs" "$out/$k.tsv" "$n" 0 629 >"$out/$k-rf.tsv" 2>"$out/$k.log"
    audit+=("$k" "$out/$k.tsv" "$n")
done
"$out/overlap" "$old" "$older" "$grammar" "$total" "$out/baseline.tsv" "${audit[@]}" >"$out/overlap.tsv"
python3 -B "$here/b24_distance_shared.py" "$out"
python3 -B "$here/b24_distance_report.py" "$out" "${panels[@]}"
sed 's@  distance/@  @' "$pub/A24-B24/d10-distance-pins.sha256" | (cd "$out" && sha256sum --quiet --check)
