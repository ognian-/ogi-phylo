#!/usr/bin/env bash
# Rebuild B34 from the pinned B33 grammar or validate an existing run.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
python=${PYTHON:-python3}
if [[ $# -lt 2 || $# -gt 3 ]]; then
    echo "usage: $0 LARCH3 NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check ARCHIVE [RESULTS_ROOT]" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A34-B34
root=$(realpath -e "${3:-$t/../../../ogi-phylo-results}")
(cd "$root"; sha256sum --quiet -c "$tables/b34-enrich-sources.sha256")
compare() {
    cmp "$t/b34_enrich_protocol.txt" "$x/protocol.txt"
    cmp "$t/b34_enrich_control.txt" "$x/control.txt"
    for path in "$tables"/b34-enrich-*;do
        name=${path##*/b34-enrich-}
        [[ $name == sources.sha256 ]] || cmp "$x/$name" "$path"
    done
}
if [[ $1 == --check ]];then
    x=$(realpath -e "$2")
    compare
    "$python" -B "$t/b34_enrich_report.py" --check "$x" "$root"
    exit
fi
tool=$(realpath -e "$1")
mkdir "$2"
x=$(realpath -e "$2")
obs=$root/larch3-A19-B19.eMcgLgLA/enrichment/obs.txt
tree=$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb
b=$root/larch3-A33-B33.E0k2xWC6/enrichment
count() { tail -1 "$1/batches.tsv" |cut -f8; }
start=("$obs" "$b/full/restricted.tsv" "$(count "$b/full")" "$b/dormant.tsv" "$x/")
args=(--source "$tree" --memory-mib 7200 --work 400000000000 --seconds 7200 --compact --menus "$x/full.list")
for binary in draw pack market validate endpoints ties;do
    campaign=34
    if [[ $binary == endpoints ]];then campaign=28;fi
    if [[ $binary == ties ]];then campaign=27;fi
    g++ -O2 -march=native -std=c++20 "$t/b${campaign}_enrich_$binary.cpp" -o "$x/$binary" -lgmpxx -lgmp
done
cp "$t/b34_enrich_protocol.txt" "$x/protocol.txt"
cp "$t/b34_enrich_control.txt" "$x/control.txt"
(cd "$x"; sha256sum control.txt >control.sha256; cmp "$tables/b34-enrich-control.sha256" control.sha256)
(cd "$x"; sha256sum protocol.txt >lock.sha256; cmp "$tables/b34-enrich-lock.sha256" lock.sha256)
"$x/draw" "${start[@]}" >"$x/inventory.tsv"
(cd "$x"; sha256sum lock.sha256 inventory.tsv draws.tsv drawing.tsv waves.tsv donors.tsv dormant.tsv \
   claims.tsv packets.tsv parent-credit.tsv first.tsv >holdout.sha256; cmp "$tables/b34-enrich-holdout.sha256" holdout.sha256)
g++ -O2 -march=native -std=c++20 "$t/b34_enrich_previous.cpp" -o "$x/previous-draw" -lgmpxx -lgmp
mkdir "$x/previous"
"$x/previous-draw" "$obs" "$b/full/restricted.tsv" "$(count "$b/full")" "$b/dormant.tsv" "$x/previous/" >"$x/previous/inventory.tsv"
cmp "$x/inventory.tsv" "$x/previous/inventory.tsv"
cmp "$x/dormant.tsv" "$x/previous/dormant.tsv"
for name in claims.tsv donors.tsv packets.tsv draws.tsv drawing.tsv waves.tsv;do cmp "$x/$name" "$x/previous/$name";done
"$x/pack" "$b/full/restricted.tsv" "$(count "$b/full")" "$x/dormant.tsv" "$x/claims.tsv" "$x/packed.tsv" >"$x/packing.tsv"
"$x/validate" "$obs" "$b/full/restricted.tsv" "$(count "$b/full")" "$x/" >"$x/audit.tsv"
printf '%s\n' "$x/packed.tsv" >"$x/full.list"
"$tool" symbolic-topologies "${args[@]}" --out "$x/full" >"$x/full.produce.json"
[[ $(tail -1 "$x/full/batches.tsv" |cut -f7) == 629 ]]
"$tool" verify-symbolic "${args[@]}" --result "$x/full" >"$x/full.verify.json"
chart=("$(count "$b/full")" "$x/full/restricted.tsv" "$(count "$x/full")")
"$x/market" "$b/full/restricted.tsv" "${chart[@]}" >"$x/product.tsv"
"$x/market" "${chart[@]}" "$x/"
mkdir "$x/endpoint"
(cd "$x/endpoint"; ln -s ../claims.tsv ../packets.tsv .)
"$x/endpoints" "${chart[@]}" "$x/endpoint/" >"$x/incidence.tsv"
cmp "$x/endpoint/scope.tsv" "$x/scope.tsv"
mkdir "$x/roles"
(cd "$x/roles"; ln -s ../claims.tsv ../packets.tsv .)
"$x/ties" "${chart[@]}" "$x/roles/"
"$python" -B "$t/b34_enrich_report.py" "$x" "$root"
compare
