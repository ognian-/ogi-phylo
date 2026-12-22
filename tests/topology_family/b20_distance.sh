#!/usr/bin/env bash
# NEW_DIR [RESULTS_ROOT]. A19 provides the observations, A18 the first
# live grammar and prior adjacent proof. Generate all scratch from raw
# grammar rows, never from a supplied cache or a list of negative hits.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
mkdir -- "$1"
out=$(realpath -e -- "$1")
archive="$here/../../publication"
a18="$root/larch3-A18-B18.gDtsiCTc"
a19="$root/larch3-A19-B19.eMcgLgLA"
grep -E '  pool/(last-adjacent.tsv|panel-640/(closure.tsv|batches.tsv))$' "$archive/benchmark-a18-b18.sha256" |
    (cd "$a18" && sha256sum --check)
cmp "$a18/pool/last-adjacent.tsv" "$archive/A18-B18/d10-pool-last-adjacent.tsv"
grep -E '  enrichment/(obs.txt|third/(closure.tsv|batches.tsv))$' "$archive/A19-B19/d10-enrich.sha256" |
    (cd "$a19" && sha256sum --check)
for suffix in '' _pair _volume; do
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/b20_distance$suffix.cpp" \
        -lgmpxx -lgmp -o "$out/check$suffix"
done
python3 -B "$here/b20_distance_literal.py" "$out/check" "$out/check_pair" "$out/check_volume" "$out"
panel() {
    local tag=$1 folder=$2 count
    mkdir "$out/$tag"
    count=$(tail -1 "$folder/batches.tsv" | cut -f8)
    time "$out/check" "$a19/enrichment/obs.txt" "$folder/closure.tsv" "$count" "$out/$tag" \
        2>"$out/$tag/envelope.log"
    time "$out/check_pair" "$out/$tag" 2>"$out/$tag/pair.log"
    time "$out/check_volume" "$out/$tag" "$count" >"$out/$tag/volume.tsv"
    rm "$out/$tag/cache.bin"
}
panel M "$a18/pool/panel-640"
panel third "$a19/enrichment/third"
python3 -B "$here/b20_distance_report.py" "$out" M third
sed 's@  distance/@  @' "$archive/A20-B20/d10-distance-pins.sha256" | (cd "$out" && sha256sum --check --quiet)
