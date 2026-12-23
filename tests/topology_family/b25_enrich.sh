#!/usr/bin/env bash
# Standalone B25 d10 acquisition or read-only validation of the archive.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
if [[ $# -lt 2 || $# -gt 3 ]]; then
    echo "usage: $0 LARCH3 NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check ARCHIVE [RESULTS_ROOT]" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A25-B25
root=$(realpath -e "${3:-$t/../../../ogi-phylo-results}")
(cd "$root" && sha256sum --quiet -c "$tables/b25-enrich-sources.sha256")
compare() {
    cmp "$t/b25_enrich_protocol.txt" "$x/protocol.txt"
    for path in "$tables"/b25-enrich-*; do
        name=${path##*/b25-enrich-}
        [[ $name == sources.sha256 ]] || cmp "$x/$name" "$path"
    done
}
if [[ $1 == --check ]]; then
    x=$(realpath -e "$2")
    compare
    python3 -B "$t/b25_enrich_report.py" --check "$x" "$root"
    exit
fi
tool=$(realpath -e "$1")
mkdir "$2"
x=$(realpath -e "$2")
obs=$root/larch3-A19-B19.eMcgLgLA/enrichment/obs.txt
tree=$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb
b=$root/larch3-A23-B23.7YViPMG3/enrichment/wave
c=$root/larch3-A24-B24.zSsgzIxi/enrichment/full
count() { tail -1 "$1/batches.tsv" |cut -f8; }
compile() {
    g++ "${3:--O3}" -march=native -std=c++20 "$t/b$1.cpp" -o "$x/$2" -lgmpxx -lgmp
}
prior=("$obs" "$b/restricted.tsv" "$(count "$b")" "$c/restricted.tsv" "$(count "$c")" "$x/")
printf '%s\n' "$b/restricted.tsv" "$c/../dormant.tsv" "$c/../claims.tsv" >"$x/old.list"
compile 25_enrich_draw draw
"$x/draw" "${prior[@]}" 6000000 6000000 >"$x/inventory.tsv"
compile 24_cross_domains domains
"$x/domains" "$obs" "$c/restricted.tsv" "$(count "$c")" "$x/"
compile 25_enrich_menu menu
"$x/menu" "$b/restricted.tsv" "$c/restricted.tsv" "$x/" 6000000 >"$x/workspace.tsv"
cp "$t/b25_enrich_protocol.txt" "$x/protocol.txt"
(cd "$x" && sha256sum protocol.txt >lock.sha256 &&
 sha256sum lock.sha256 inventory.tsv domains.tsv stale-prices.tsv fresh-prices.tsv stale.tsv fresh.tsv \
   dormant.tsv workspace.tsv packets.tsv claims.tsv >holdout.sha256 &&
 cmp "$tables/b25-enrich-holdout.sha256" holdout.sha256)
printf '%s\n' "$c/restricted.tsv" "$x/dormant.tsv" "$x/claims.tsv" >"$x/full.list"
args=(--source "$tree" --memory-mib 6200 --work 400000000000 --seconds 7200 --compact)
"$tool" symbolic-topologies "${args[@]}" --menus "$x/full.list" --out "$x/full" >"$x/full.produce.json"
"$tool" verify-symbolic "${args[@]}" --menus "$x/full.list" --result "$x/full" >"$x/full.verify.json"
compile 25_enrich_audit audit -O2
"$x/audit" "$c/restricted.tsv" "$(count "$c")" "$x/full/restricted.tsv" "$(count "$x/full")" \
    "$x/" >"$x/product.tsv"
compile 24_cross_witness witness
for k in 134 26; do
    "$x/witness" "$b/restricted.tsv" "$c/restricted.tsv" "$x/" "$k"
    mv "$x/exceptions.tsv" "$x/exceptions-$k.tsv"
done
compile 25_cross_realize realize
"$x/realize" "${prior[@]}"
python3 -B "$t/b25_enrich_report.py" "$x" "$root"
compare
