#!/usr/bin/env bash
# Reproduce B27 d10 enrichment or check an archived run without edits.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
if [[ $# -lt 2 || $# -gt 3 ]]; then
    echo "usage: $0 LARCH3 NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check ARCHIVE [RESULTS_ROOT]" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A27-B27
root=$(realpath -e "${3:-$t/../../../ogi-phylo-results}")
(cd "$root" && sha256sum --quiet -c "$tables/b27-enrich-sources.sha256")
compare() {
    cmp "$t/b27_enrich_protocol.txt" "$x/protocol.txt"
    cmp "$t/b27_enrich_pricing.txt" "$x/pricing.txt"
    for path in "$tables"/b27-enrich-*;do
        name=${path##*/b27-enrich-}
        [[ $name == sources.sha256 ]] || cmp "$x/$name" "$path"
    done
}
if [[ $1 == --check ]];then
    x=$(realpath -e "$2")
    compare
    python3 -B "$t/b27_enrich_report.py" --check "$x" "$root"
    exit
fi
tool=$(realpath -e "$1")
mkdir "$2"
x=$(realpath -e "$2")
obs=$root/larch3-A19-B19.eMcgLgLA/enrichment/obs.txt
tree=$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb
b=$root/larch3-A26-B26.aSa3Lwr5/enrichment
count() { tail -1 "$1/batches.tsv" |cut -f8; }
start=("$obs" "$b/full/restricted.tsv" "$(count "$b/full")" "$b/dormant.tsv" "$x/")
args=(--source "$tree" --memory-mib 7200 --work 400000000000 --seconds 7200 --compact)
for binary in draw market ties pack;do
    g++ -O2 -march=native -std=c++20 "$t/b27_enrich_$binary.cpp" -o "$x/$binary" -lgmpxx -lgmp
done
cp "$t/b27_enrich_protocol.txt" "$x/protocol.txt"
(cd "$x" && sha256sum protocol.txt >lock.sha256 && cmp "$tables/b27-enrich-lock.sha256" lock.sha256)
"$x/draw" "${start[@]}" >"$x/inventory.tsv"
printf '%s\n' "$b/full/restricted.tsv" "$x/dormant.tsv" "$x/claims.tsv" >"$x/full.list"
(cd "$x" && sha256sum lock.sha256 inventory.tsv draws.tsv waves.tsv heap.tsv donors.tsv dormant.tsv \
   claims.tsv packets.tsv >holdout.sha256 && cmp "$tables/b27-enrich-holdout.sha256" holdout.sha256)
cp "$t/b27_enrich_pricing.txt" "$x/pricing.txt"
(cd "$x" && sha256sum holdout.sha256 pricing.txt >pricing.sha256 && cmp "$tables/b27-enrich-pricing.sha256" pricing.sha256)
"$x/pack" "$b/full/restricted.tsv" "$(count "$b/full")" "$x/dormant.tsv" "$x/claims.tsv" "$x/packed.tsv" >"$x/packing.tsv"
printf '%s\n' "$x/packed.tsv" >"$x/compact.list"
"$tool" symbolic-topologies "${args[@]}" --menus "$x/full.list" --out "$x/full" >"$x/full.produce.json"
[[ $(tail -1 "$x/full/batches.tsv" |cut -f7) == 629 ]]
"$tool" verify-symbolic "${args[@]}" --menus "$x/full.list" --result "$x/full" >"$x/full.verify.json"
chart=("$(count "$b/full")" "$x/full/restricted.tsv" "$(count "$x/full")")
"$x/market" "$b/full/restricted.tsv" "${chart[@]}" >"$x/product.tsv"
"$x/market" "${chart[@]}" "$x/"
mkdir "$x/short"
(cd "$x/short" && ln -s ../claims.tsv ../packets.tsv .)
"$x/market" "${chart[@]}" "$x/short/" --short
mkdir "$x/roles"
(cd "$x/roles" && ln -s ../claims.tsv ../packets.tsv .)
"$x/ties" "${chart[@]}" "$x/roles/"
python3 -B "$t/b27_enrich_report.py" "$x" "$root"
compare
