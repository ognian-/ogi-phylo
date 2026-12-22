#!/usr/bin/env bash
# NEW_DIR [RESULTS_ROOT]. Optional RF_CAPS selects a different set of
# exploratory caps. The official replay uses the checked panel.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
mkdir -- "$1"
out=$(realpath -e -- "$1")
pub="$here/../../publication"
source19="$root/larch3-A19-B19.eMcgLgLA"
source22="$root/larch3-A22-B22.UlN4aieW"
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$source19" && sha256sum --check)
awk -F'\t' '$1=="full/restricted.tsv" {print $2 "  " $1}' "$pub/A22-B22/b22-pins.tsv" |
    (cd "$source22/enrichment" && sha256sum --check)
obs="$source19/enrichment/obs.txt"
grammar="$source22/enrichment/full/restricted.tsv"
total=$(awk -F'\t' '$1=="full"{print $3}' "$pub/A22-B22/b22-counts.tsv")
build_check() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
build_check b22_distance_adjacent adjacent
build_check b21_distance_expand expand
build_check b20_distance check
build_check b20_distance_pair pair
build_check b20_distance_volume volume
build_check b23_distance_rf rf
build_check b23_distance_paths paths
build_check b23_distance_bridge bridge
mkdir "$out/full" "$out/literal"
python3 -B "$here/b23_distance_literal.py" "$out/rf" "$out/paths" "$out/expand" "$out/literal" \
    >"$out/literal.log" 2>&1
python3 -B "$here/b23_distance_sankoff.py" "$out/rf" "$out/sankoff.tsv" >"$out/sankoff.log" 2>&1
full="$out/full"
time "$out/expand" "$obs" "$grammar" "$total" "$full/raw.tsv" >"$full/expanded.tsv"
time "$out/adjacent" "$obs" "$full/raw.tsv" "$total" "$full/shapes.tsv" >"$full/adjacent.tsv" 2>"$full/adjacent.log"
time "$out/check" "$obs" "$full/raw.tsv" "$total" "$full" 2>"$full/envelope.log"
time "$out/pair" "$full" 2>"$full/pair.log"
time "$out/volume" "$full" "$total" >"$full/volume.tsv"
rm "$full/cache.bin"
time "$out/paths" "$obs" "$grammar" "$total" 4096 297 "$out/long-paths.tsv" >"$out/long-walks.tsv" 2>"$out/long-walks.log"
time "$out/paths" "$obs" "$grammar" "$total" 16 297 "$out/fast-paths.tsv" >"$out/fast-walks.tsv" 2>"$out/fast-walks.log"
time "$out/paths" "$obs" "$grammar" "$total" 16 297 "$out/broad-paths.tsv" broad >"$out/broad-walks.tsv" 2>"$out/broad-walks.log"
time "$out/bridge" "$obs" "$grammar" "$total" "$out/long-paths.tsv" 4096 "$out/joint-paths.tsv" >"$out/bridge.tsv" 2>"$out/bridge.log"
python3 -B "$here/b23_distance_verify.py" "$obs" "$grammar" "$out"
python3 -B "$here/b23_distance_joint.py" "$grammar" "$out/joint-paths.tsv" "$out/joint.tsv"
readarray -t caps < <(tail -n +2 "$pub/A23-B23/d10-distance-rf.tsv" | cut -f1)
if [[ -n ${RF_CAPS:-} ]]; then read -r -a caps <<<"$RF_CAPS"; fi
for cap in "${caps[@]}"; do
    time "$out/rf" "$obs" "$grammar" "$total" "$cap" 629 >"$out/rf$cap.tsv" 2>"$out/rf$cap.log"
done
python3 -B "$here/b23_distance_report.py" "$out" "${caps[@]}"
if [[ -z ${RF_CAPS:-} ]]; then
    sed 's@  distance/@  @' "$pub/A23-B23/d10-distance-pins.sha256" | (cd "$out" && sha256sum --quiet --check)
fi
rm "$full/raw.tsv"
