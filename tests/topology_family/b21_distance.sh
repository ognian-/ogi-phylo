#!/usr/bin/env bash
# NEW_DIR [RESULT_ROOT]. Use a fresh scratch directory. All proof inputs
# are earlier signed grammars and observations. A warm stream is always
# regenerated during this invocation.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
mkdir -- "$1"
out=$(realpath -e -- "$1")
pub="$here/../../publication"
old="$root/larch3-A19-B19.eMcgLgLA"
prior="$root/larch3-A20-B20.Y4qyDlQF"
grep -E '  enrichment/(obs.txt|third/(closure.tsv|batches.tsv))$' "$pub/A19-B19/d10-enrich.sha256" |
    (cd "$old" && sha256sum --check)
grep -E '  distance/third/.*.tsv$' "$pub/A20-B20/d10-distance-pins.sha256" |
    (cd "$prior" && sha256sum --check)
awk -F'\t' '$1=="updates/restricted.tsv" {print $2 "  AB/restricted.tsv"}' "$pub/A20-B20/b20-pins.tsv" |
    (cd "$prior/enrichment" && sha256sum --check)
obs="$old/enrichment/obs.txt"
third="$old/enrichment/third"
count=$(tail -1 "$third/batches.tsv" | cut -f8)
total=$(tail -1 "$pub/A20-B20/b20-attribution.tsv" | cut -f5)
build_check() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror -I"$here" "$1" -lgmpxx -lgmp -o "$out/$2"
}
# The threshold is a hard stop, never an approximate success. Keep the
# A18 implementation unchanged and raise this one control in scratch.
sed 's/Wide limit=50000000;/Wide limit=1000000000;/' "$here/a18_expand_screen.cpp" >"$out/reference.cpp"
grep -q 'Wide limit=1000000000;' "$out/reference.cpp"
build_check "$out/reference.cpp" reference
build_check "$here/b21_distance_classes.cpp" classes
build_check "$here/b21_distance_expand.cpp" expand
for suffix in '' _pair _volume; do
    build_check "$here/b20_distance$suffix.cpp" "check$suffix"
done
"$out/classes" >"$out/table.tsv"
mkdir "$out/literal" "$out/AB"
python3 -B "$here/b21_distance_literal.py" "$out/reference" "$out/classes" "$out/expand" "$out/literal" \
    >"$out/literal.log" 2>&1
time "$out/reference" "$obs" "$third/closure.tsv" "$count" >"$out/reference.tsv" 2>"$out/reference.log"
ab="$out/AB"
time "$out/expand" "$obs" "$prior/enrichment/AB/restricted.tsv" "$total" "$ab/raw.tsv" >"$ab/expanded.tsv"
time "$out/check" "$obs" "$ab/raw.tsv" "$total" "$ab" 2>"$ab/envelope.log"
time "$out/check_pair" "$ab" 2>"$ab/pair.log"
time "$out/check_volume" "$ab" "$total" >"$ab/volume.tsv"
time "$out/classes" --pilot "$ab/cache.bin" 2>"$ab/classes.log"
time "$out/reference" "$obs" "$ab/raw.tsv" "$total" >"$ab/reference.tsv" 2>"$ab/reference.log"
python3 -B "$here/b21_distance_report.py" "$out" "$prior"
sed 's@  distance/@  @' "$pub/A21-B21/d10-distance-pins.sha256" | (cd "$out" && sha256sum --quiet --check)
rm "$ab/cache.bin" "$ab/raw.tsv"
