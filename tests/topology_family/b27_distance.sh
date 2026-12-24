#!/usr/bin/env bash
# NEW_DIR [RESULTS_ROOT] runs the d10 audit. --check ARCHIVE_DISTANCE_DIR
# validates the deterministic receipts without writing to the archive.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
pub="$here/../../publication"
pins="$pub/A27-B27/d10-distance-pins.sha256"
verify_receipts() {
    sed 's@  distance/@  @' "$pins" | (cd "$out" && sha256sum --quiet --check)
    cmp "$pins" "$out/d10-distance-pins.sha256"
}
usage() {
    printf 'Usage: %s NEW_DIR [RESULTS_ROOT]\n       %s --check ARCHIVE_DISTANCE_DIR\n' "$0" "$0" >&2
}
if [[ ${1:-} == --help ]]; then usage; exit 0; fi
if [[ $# -lt 1 || $# -gt 2 ]]; then usage; exit 2; fi
if [[ ${1:-} == --check ]]; then
    if [[ $# != 2 ]]; then usage; exit 2; fi
    out=$(realpath -e -- "$2")
    verify_receipts
    python3 -B "$here/b27_distance_report.py" "$out" --check
    exit
fi
root=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
mkdir -- "$1"
out=$(realpath -e -- "$1")
source19="$root/larch3-A19-B19.eMcgLgLA"
source24="$root/larch3-A24-B24.zSsgzIxi"
source25="$root/larch3-A25-B25.utnRMJaI"
source26="$root/larch3-A26-B26.aSa3Lwr5"
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$source19" && sha256sum --check)
awk -F'\t' '$1=="full/restricted.tsv" {print $2 "  " $1}' "$pub/A25-B25/b25-enrich-pins.tsv" |
    (cd "$source25/enrichment" && sha256sum --check)
awk -F'\t' '$1=="full/restricted.tsv" {print $2 "  " $1}' "$pub/A26-B26/b26-enrich-pins.tsv" |
    (cd "$source26/enrichment" && sha256sum --check)
(cd "$source24" && sha256sum --quiet --check "$pub/A24-B24/d10-distance-pins.sha256")
(cd "$source26" && sha256sum --quiet --check "$pub/A26-B26/d10-distance-pins.sha256")
command -v zstd >/dev/null
obs="$source19/enrichment/obs.txt"
old="$source25/enrichment/full/restricted.tsv"
grammar="$source26/enrichment/full/restricted.tsv"
anchor="$source26/distance/panel-10-26-34.tsv"
total=$(awk -F'\t' '$1=="full"{print $6}' "$pub/A26-B26/b26-enrich-result.tsv")
build_check() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
build_check b22_distance_adjacent adjacent
build_check b20_distance_pair pair
build_check b20_distance_volume volume
build_check b26_distance_check check
build_check b26_distance_adjacent grouped
build_check b26_distance_proof proof
for k in menu splice gate frontier optional overlap control; do
    build_check "b27_distance_$k" "$k"
done
count() { tail -n1 "$1" | cut -f3; }
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$here/b27_distance_control.py" "$out/control" "$out/sankoff.tsv" 2>"$out/control.log"

# Reopen the smallest complete cuts. Their proofs become premises for
# the subsequent optional-state slice.
python3 -B "$here/b27_distance_panels.py" small "$anchor" "$grammar" "$out"
a="$anchor"
for n in 17 34; do
    b="$out/panel-$n.tsv"
    m=$(awk -v n=$n '$1==n&&$6==1{print $2}' "$out/mandatory.tsv")
    time "$out/proof" "$obs" "$m" "$a" "$(count "$a")" "$b" "$(count "$b")" >"$out/$n-proof.tsv" 2>"$out/$n.log"
    a="$b"
done
base="$a"
"$out/menu" "$base" "$(count "$base")" "$grammar" "$total" >"$out/candidates.tsv"
python3 -B "$here/b27_distance_panels.py" select "$out" >"$out/selected.txt"
pairs=()
args=()
while read -r i j; do pairs+=("$i" "$j"); done <"$out/selected.txt"
"$out/splice" "$base" "$(count "$base")" "$grammar" "$total" "$out" "${pairs[@]}" >"$out/active.tsv"
while read -r i j; do
    a="$out/$i-old.tsv"
    b="$out/$i-new.tsv"
    m=$(awk -v n=$i '$1==n{print $4}' "$out/candidates.tsv")
    args+=("$i" "$m" "$a" "$(count "$a")" "$b" "$(count "$b")")
done <"$out/selected.txt"
time "$out/gate" "$obs" "${args[@]}" >"$out/gates.tsv" 2>"$out/gates.log"
i=$(awk 'NR>1&&$NF==1{print $1}' "$out/gates.tsv")
[[ $i =~ ^[0-9]+$ ]]
a="$out/$i-old.tsv"
b="$out/$i-new.tsv"
m=$(awk -v n=$i '$1==n{print $4}' "$out/candidates.tsv")
time "$out/frontier" "$obs" "$m" "$a" "$(count "$a")" "$out" >"$out/frontier.tsv" 2>"$out/frontier.log"
time "$out/optional" "$obs" "$m" "$a" "$(count "$a")" "$b" "$(count "$b")" "$out" >"$out/optional.tsv" 2>"$out/optional.log"
args=()
for f in "$old" "$grammar" "$base" "$a" "$b" "$source24/distance/1000-10.tsv" "$source24/distance/2000-14.tsv"; do
    args+=("$f" "$(count "$f")")
done
time "$out/overlap" "${args[@]}" "$out/marked.tsv" >"$out/overlap.tsv"

# The raw ordering, site projections and physical products are shared.
full="$out/full"
mkdir "$full"
ln -s /dev/stdout "$full/cache.bin"
time "$out/check" "$obs" "$grammar" "$total" "$full" 2>"$full/envelope.log" | zstd -q --single-thread -1 -c >"$full/cache.zst"
ln -sfn /dev/stdin "$full/cache.bin"
time zstd -q -dc "$full/cache.zst" | "$out/pair" "$full" 2>"$full/pair.log"
time zstd -q -dc "$full/cache.zst" | { "$out/grouped" "$obs" "$full" >"$full/adjacent.tsv" 2>"$full/adjacent.log"; cat >/dev/null; }
time zstd -q -dc "$full/cache.zst" | { "$out/volume" "$full" "$total" >"$full/volume.tsv"; cat >/dev/null; }
rm "$full/cache.bin" "$full/cache.zst"
python3 -B "$here/b27_distance_report.py" "$out"
verify_receipts
