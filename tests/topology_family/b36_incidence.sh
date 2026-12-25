#!/usr/bin/env bash
set -euo pipefail
t=$(dirname "$(realpath "$0")")
x=$(realpath -e "$1")
for name in b28_enrich_endpoints b27_enrich_ties;do
    "${CXX:-g++}" -std=c++20 -O2 -march=native "$t/$name.cpp" -lgmpxx -lgmp -o "$x/$name"
done
base=$(cut -f9 "$x/counts.tsv"|sed -n '2p')
chart=("$base" "$x/full/restricted.tsv" "$(tail -1 "$x/full/batches.tsv"|cut -f8)")
for dir in endpoint roles; do
    mkdir "$x/$dir"
    (cd "$x/$dir";ln -s ../claims.tsv ../packets.tsv .)
done
"$x/b28_enrich_endpoints" "${chart[@]}" "$x/endpoint/" >"$x/incidence.tsv"
cmp "$x/endpoint/scope.tsv" "$x/scope.tsv"
"$x/b27_enrich_ties" "${chart[@]}" "$x/roles/"
