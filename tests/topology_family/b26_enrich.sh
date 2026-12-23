#!/usr/bin/env bash
# Reproduce B26 d10 enrichment or check an archived run without edits.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
if [[ $# -lt 2 || $# -gt 3 ]]; then
    echo "usage: $0 LARCH3 NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check ARCHIVE [RESULTS_ROOT]" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A26-B26
root=$(realpath -e "${3:-$t/../../../ogi-phylo-results}")
(cd "$root" && sha256sum --quiet -c "$tables/b26-enrich-sources.sha256")
compare() {
    cmp "$t/b26_enrich_protocol.txt" "$x/protocol.txt"
    for path in "$tables"/b26-enrich-*;do
        name=${path##*/b26-enrich-}
        [[ $name == sources.sha256 ]] || cmp "$x/$name" "$path"
    done
}
if [[ $1 == --check ]];then
    x=$(realpath -e "$2")
    compare
    python3 -B "$t/b26_enrich_report.py" --check "$x" "$root"
    exit
fi
tool=$(realpath -e "$1")
mkdir "$2"
x=$(realpath -e "$2")
obs=$root/larch3-A19-B19.eMcgLgLA/enrichment/obs.txt
tree=$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb
b=$root/larch3-A25-B25.utnRMJaI/enrichment
count() { tail -1 "$1/batches.tsv" |cut -f8; }
start=("$obs" "$b/full/restricted.tsv" "$(count "$b/full")" "$b/dormant.tsv" "$x/")
args=(--source "$tree" --memory-mib 6200 --work 400000000000 --seconds 7200 --compact)
build_chart() {
    "$tool" symbolic-topologies "${args[@]}" --menus "$x/$1.list" --out "$x/$1" >"$x/$1.produce.json"
    [[ $(tail -1 "$x/$1/batches.tsv" |cut -f7) == 629 ]]
    "$tool" verify-symbolic "${args[@]}" --menus "$x/$1.list" --result "$x/$1" >"$x/$1.verify.json"
}
product() {
    "$x/market" "$1/restricted.tsv" "$(count "$1")" "$2/restricted.tsv" "$(count "$2")"
}
for binary in draw market ties;do
    g++ -O2 -march=native -std=c++20 "$t/b26_enrich_$binary.cpp" -o "$x/$binary" -lgmpxx -lgmp
done
g++ -O2 -march=native -std=c++20 "$t/b26_enrich_mix.cpp" -o "$x/mixture" -lgmpxx -lgmp
g++ -O2 -march=native -std=c++20 "$t/b26_enrich_remote.cpp" -o "$x/evaluate-remote" -lgmpxx -lgmp
"$x/draw" "${start[@]}" 2000000 >"$x/preinventory.tsv"
printf '%s\n' "$b/full/restricted.tsv" "$x/dormant.tsv" "$x/preclaims.tsv" >"$x/prefix.list"
cp "$t/b26_enrich_protocol.txt" "$x/protocol.txt"
(cd "$x" && sha256sum preinventory.tsv predraws.tsv prepackets.tsv preclaims.tsv dormant.tsv >pre.sha256 &&
 sha256sum protocol.txt pre.sha256 >lock.sha256 && cmp "$tables/b26-enrich-lock.sha256" lock.sha256)
build_chart prefix
product "$b/full" "$x/prefix" >"$x/preproduct.tsv"
"$x/draw" "${start[@]}" 500000 "$x/prefix/restricted.tsv" "$(count "$x/prefix")" >"$x/inventory.tsv"
cp "$x/prefix.list" "$x/full.list"
printf '%s\n' "$x/claims.tsv" >>"$x/full.list"
(cd "$x" && sha256sum lock.sha256 prefix/batches.tsv prefix/restricted.tsv inventory.tsv draws.tsv \
   claims.tsv packets.tsv >holdout.sha256 && cmp "$tables/b26-enrich-holdout.sha256" holdout.sha256)
build_chart full
product "$x/prefix" "$x/full" >"$x/product.tsv"
product "$b/full" "$x/full" >"$x/complete-product.tsv"
chart=("$(count "$x/prefix")" "$x/full/restricted.tsv" "$(count "$x/full")")
"$x/market" "${chart[@]}" "$x/" 500000
mkdir "$x/roles"
(cd "$x/roles" && ln -s ../claims.tsv ../packets.tsv .)
"$x/ties" "${chart[@]}" "$x/roles/"
mkdir "$x/mix"
(cd "$x/mix" && ln -s ../claims.tsv ../packets.tsv .)
"$x/mixture" "${chart[@]}" "$x/mix/"
mkdir "$x/remote"
(cd "$x/remote" && ln -s ../claims.tsv ../packets.tsv .)
python3 -B "$t/b26_enrich_remote.py" "$x"
"$x/evaluate-remote" "${chart[@]}" "$x/"
python3 -B "$t/b26_enrich_report.py" "$x" "$root"
compare
