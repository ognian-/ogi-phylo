#!/usr/bin/env bash
# NEW_DIR [RESULTS_ROOT]. Set DENSE_CHECK=1 for the additional old
# adjacent sweep on the entire wave chart. Always run both on fixtures.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
mkdir -- "$1"
out=$(realpath -e -- "$1")
pub="$here/../../publication"
source19="$root/larch3-A19-B19.eMcgLgLA"
source20="$root/larch3-A20-B20.Y4qyDlQF"
source21="$root/larch3-A21-B21.zMYXFzug"
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$source19" && sha256sum --check)
awk -F'\t' '$1=="updates/restricted.tsv" {print $2 "  AB/restricted.tsv"}' "$pub/A20-B20/b20-pins.tsv" |
    (cd "$source20/enrichment" && sha256sum --check)
awk -F'\t' '$1=="wave/restricted.tsv" {print $2 "  " $1}' "$pub/A21-B21/b21-wave-pins.tsv" |
    (cd "$source21/enrichment" && sha256sum --check)
grep -E '  distance/AB/(raw.sha256|groups.tsv|expanded.tsv)$' "$pub/A21-B21/d10-distance-pins.sha256" |
    (cd "$source21" && sha256sum --check)
obs="$source19/enrichment/obs.txt"
old="$source21/distance/AB"
prior=$(tail -1 "$pub/A21-B21/d10-distance-expanded.tsv" | cut -f8)
total=$(awk -F'\t' '$1=="wave"{print $3}' "$pub/A21-B21/b21-wave-counts.tsv")
build_check() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror -I"$here" "$1" -lgmpxx -lgmp -o "$out/$2"
}
sed 's/Wide limit=50000000;/Wide limit=1000000000;/' "$here/a18_expand_screen.cpp" >"$out/reference.cpp"
grep -q 'Wide limit=1000000000;' "$out/reference.cpp"
build_check "$out/reference.cpp" reference
build_check "$here/b22_distance_adjacent.cpp" adjacent
build_check "$here/b21_distance_expand.cpp" expand
build_check "$here/b20_distance.cpp" check
build_check "$here/b20_distance_pair.cpp" pair
build_check "$here/b20_distance_volume.cpp" volume
mkdir "$out/AB" "$out/wave" "$out/literal"
"$out/adjacent" >"$out/table.tsv"
python3 -B "$here/b22_distance_literal.py" "$out/reference" "$out/adjacent" "$out/expand" "$out/literal" \
    >"$out/literal.log" 2>&1
wave="$out/wave"
time "$out/expand" "$obs" "$source21/enrichment/wave/restricted.tsv" "$total" "$wave/raw.tsv" >"$wave/expanded.tsv"
time "$out/adjacent" "$obs" "$wave/raw.tsv" "$total" "$wave/shapes.tsv" >"$wave/adjacent.tsv" 2>"$wave/adjacent.log"
if [[ ${DENSE_CHECK:-0} == 1 ]]; then
    time "$out/reference" "$obs" "$wave/raw.tsv" "$total" >"$wave/dense.tsv" 2>"$wave/dense.log"
    cmp "$wave/adjacent.tsv" "$wave/dense.tsv"
fi
time "$out/check" "$obs" "$wave/raw.tsv" "$total" "$wave" 2>"$wave/envelope.log"
time "$out/pair" "$wave" 2>"$wave/pair.log"
time "$out/volume" "$wave" "$total" >"$wave/volume.tsv"
time "$out/expand" "$obs" "$source20/enrichment/AB/restricted.tsv" "$prior" "$out/AB/raw.tsv" >"$out/AB/expanded.tsv"
cmp "$out/AB/expanded.tsv" "$old/expanded.tsv"
(cd "$out/AB" && sha256sum --check "$old/raw.sha256")
time python3 -B "$here/b22_distance_receivers.py" "$obs" "$old" "$out"
python3 -B "$here/b22_distance_report.py" "$out"
sed 's@  distance/@  @' "$pub/A22-B22/d10-distance-pins.sha256" | (cd "$out" && sha256sum --quiet --check)
rm "$wave/cache.bin" "$wave/raw.tsv" "$out/AB/raw.tsv"
