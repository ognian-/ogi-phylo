#!/usr/bin/env bash
# NEW_DIR [RESULTS_ROOT] for serial replay at 629 on the named d10 grammar.
# --check ARCHIVE_DISTANCE_DIR verifies existing receipts without writes.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
pub="$here/../../publication"
pins="$pub/A26-B26/d10-distance-pins.sha256"
verify_receipts() {
    sed 's@  distance/@  @' "$pins" | (cd "$out" && sha256sum --quiet --check)
    cmp "$pins" "$out/d10-distance-pins.sha256"
}
if [[ ${1:-} == --check ]]; then
    [[ $# == 2 ]]
    out=$(realpath -e -- "$2")
    verify_receipts
    python3 -B "$here/b26_distance_report.py" "$out" --check
    exit
fi
root=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
mkdir -- "$1"
out=$(realpath -e -- "$1")
source19="$root/larch3-A19-B19.eMcgLgLA"
source24="$root/larch3-A24-B24.zSsgzIxi"
source25="$root/larch3-A25-B25.utnRMJaI"
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$source19" && sha256sum --check)
awk -F'\t' '$1=="full/restricted.tsv" {print $2 "  " $1}' "$pub/A24-B24/b24-pins.tsv" |
    (cd "$source24/enrichment" && sha256sum --check)
awk -F'\t' '$1=="full/restricted.tsv" {print $2 "  " $1}' "$pub/A25-B25/b25-enrich-pins.tsv" |
    (cd "$source25/enrichment" && sha256sum --check)
(cd "$source24" && sha256sum --quiet --check "$pub/A24-B24/d10-distance-pins.sha256")
(cd "$source25" && sha256sum --quiet --check "$pub/A25-B25/d10-distance-pins.sha256")
command -v zstd >/dev/null
obs="$source19/enrichment/obs.txt"
old="$source24/enrichment/full/restricted.tsv"
older=$(awk -F'\t' '$1=="full"{print $7}' "$pub/A24-B24/b24-counts.tsv")
grammar="$source25/enrichment/full/restricted.tsv"
total=$(awk -F'\t' 'NR==2{print $6}' "$pub/A25-B25/b25-enrich-result.tsv")
build_check() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
build_check b22_distance_adjacent adjacent
build_check b25_distance_adjacent cached
build_check b26_distance_adjacent grouped
build_check b20_distance_pair pair
build_check b20_distance_volume volume
for k in check control overlap proof; do
    build_check "b26_distance_$k" "$k"
done
count() { tail -n1 "$1" | cut -f3; }
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$here/b26_distance_control.py" "$out/control" "$out/sankoff.tsv"
ctrl="$out/regression"
mkdir "$ctrl"
mini="$source24/distance/1000-10.tsv"
"$out/check" "$obs" "$mini" "$(count "$mini")" "$ctrl" 2>"$ctrl/envelope.log"
"$out/cached" "$obs" "$ctrl" >"$ctrl/cached.tsv" 2>"$ctrl/cached.log"
rm "$ctrl/cache.bin"
for t in expanded.tsv cached.tsv shapes.tsv; do
    cmp "$ctrl/$t" "$source25/distance/control/$t"
done
group="$ctrl/group"
mkdir "$group"
"$out/check" "$obs" "$mini" "$(count "$mini")" "$group" 2>"$group/envelope.log"
"$out/grouped" "$obs" "$group" all >"$group/cached.tsv" 2>"$group/cached.log"
cmp "$ctrl/cached.tsv" "$group/cached.tsv"
cmp "$ctrl/shapes.tsv" "$group/shapes.tsv"
rm "$group/cache.bin"

# Rank by additional named starts, then verify the selected nested chain.
python3 -B "$here/b26_distance_panels.py" "$out" "$grammar" "$source25/distance" "$source24/distance"
a="$source25/distance/2000-22.tsv"
for k in 34 26-34 10-26-34; do
    mask=$(awk -F'\t' -v n="${k%%-*}" '$1==n&&$5==1{print $2}' "$out/cuts-selected.tsv")
    b="$out/panel-$k.tsv"
    time "$out/proof" "$obs" "$mask" "$a" "$(count "$a")" "$b" "$(count "$b")" >"$out/$k-proof.tsv" 2>"$out/$k.log"
    a="$b"
done
time "$out/overlap" "$old" "$older" "$grammar" "$total" "$a" "$(count "$a")" "$out/marked.tsv" >"$out/overlap.tsv"

# In-memory raw lifting avoids a second multi-gigabyte text grammar.
# Replay the same compressed snapshot. The final two passes need only
# its prefix, so consume any unread suffix to detect stream errors.
full="$out/full"
mkdir "$full"
ln -s /dev/stdout "$full/cache.bin"
time "$out/check" "$obs" "$grammar" "$total" "$full" 2>"$full/envelope.log" | zstd -q --single-thread -1 -c >"$full/cache.zst"
ln -sfn /dev/stdin "$full/cache.bin"
time zstd -q -dc "$full/cache.zst" | "$out/pair" "$full" 2>"$full/pair.log"
time zstd -q -dc "$full/cache.zst" | { "$out/grouped" "$obs" "$full" >"$full/adjacent.tsv" 2>"$full/adjacent.log"; cat >/dev/null; }
time zstd -q -dc "$full/cache.zst" | { "$out/volume" "$full" "$total" >"$full/volume.tsv"; cat >/dev/null; }
rm "$full/cache.bin" "$full/cache.zst"
python3 -B "$here/b26_distance_report.py" "$out"
verify_receipts
