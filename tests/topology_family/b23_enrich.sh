#!/usr/bin/env bash
# Independent B23 acquisition. The native executable is unchanged.
set -euo pipefail
tool=$(realpath -e "$1")
mkdir "$2"
x=$(realpath -e "$2")
t=$(cd "$(dirname "$0")" && pwd)
root=$(realpath -e "${3:-$t/../../../ogi-phylo-results}")
a=$root/larch3-A19-B19.eMcgLgLA
y=$root/larch3-A20-B20.Y4qyDlQF/enrichment
w=$root/larch3-A21-B21.zMYXFzug/enrichment
b=$root/larch3-A22-B22.UlN4aieW/enrichment
obs=$a/enrichment/obs.txt
tree=$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb
count() { tail -1 "$1/batches.tsv" |cut -f8; }
old_count=$(count "$b/full")
compile() {
    g++ -O3 -march=native -std=c++20 "$t/b23_enrich_$1.cpp" -o "$x/${2:-$1}" -lgmpxx -lgmp
}
native_chart() {
    local name=$1
    local args=(--source "$tree" --memory-mib 5120 --work 400000000000 --seconds 3600 --compact)
    "$tool" symbolic-topologies "${args[@]}" --menus "$x/$name.list" --out "$x/$name" >"$x/$name.produce.json"
    "$tool" verify-symbolic "${args[@]}" --menus "$x/$name.list" --result "$x/$name" >"$x/$name.verify.json"
}
# Rebuild the input list under the caller's archive prefix.
printf '%s\n' "$a/context/third.q.tsv" "$y/A.tsv" "$y/B.tsv" >"$x/old.list"
for role in Na Nb Ua Ub Ra Rb Sa Sb extra F0 F1 F2 A0 A1 A2; do
    printf '%s\n' "$w/$role.tsv" >>"$x/old.list"
done
for role in P/A P/B U/A U/B N/A N/B B/A B/B L R J D E; do
    printf '%s\n' "$b/$role.tsv" >>"$x/old.list"
done
cp "$t/b23_enrich_protocol.txt" "$x/protocol.txt"
(cd "$x" && sha256sum protocol.txt >lock.sha256)
compile draw
"$x/draw" "$obs" "$b/full/restricted.tsv" "$old_count" "$x/old.list" "$x/" 20000000 >"$x/prices.tsv"
compile cross
"$x/cross" "$obs" "$b/full/restricted.tsv" "$old_count" "$x/"
compile rank
"$x/rank" "$obs" "$b/full/restricted.tsv" "$old_count" "$x/" 3200000
(cd "$x" && sha256sum -c lock.sha256 && sha256sum lock.sha256 missing.tsv neutral.tsv prices.tsv forecast.tsv grid.tsv \
   selected.tsv physical.tsv ranked.tsv positions.tsv {C,W,F,A,D,H,X,I,L,R,E}.tsv >holdout.sha256)
cp "$x/old.list" "$x/full.list"
printf '%s\n' "$x"/{C,W,F,A,D,H,X,I,L,R,E}.tsv >>"$x/full.list"
native_chart full
compile audit
"$x/audit" "$b/full/restricted.tsv" "$old_count" "$x/full/restricted.tsv" "$(count "$x/full")" "$x/" >"$x/product.tsv"
python3 -B "$t/b23_enrich_physical.py" "$x" "$root"
python3 -B "$t/b23_enrich_orphans.py" "$x" "$root"
cp "$t/b23_enrich_wave.txt" "$x/wave.txt"
(cd "$x" && sha256sum wave.txt >wave.sha256)
compile wave refresh
"$x/refresh" "$obs" "$b/full/restricted.tsv" "$old_count" "$x/full/restricted.tsv" "$(count "$x/full")" \
    "$x/" "$(tail -1 "$x/full/batches.tsv" |cut -f3)" 6000000 >"$x/inventory.tsv"
(cd "$x" && sha256sum -c wave.sha256 && sha256sum wave.sha256 inventory.tsv wave-probes.tsv wave-selection.tsv \
  {dormant,S,V,J,K,M}.tsv > adaptive.sha256)
printf '%s\n' "$x/full/restricted.tsv" "$x/dormant.tsv" "$x"/{S,V,J,K,M}.tsv >"$x/wave.list"
native_chart wave
"$x/audit" "$x/full/restricted.tsv" "$(count "$x/full")" "$x/wave/restricted.tsv" \
    "$(count "$x/wave")" "$x/" wave >"$x/wave-product.tsv"
compile factor
"$x/factor" "$obs" "$b/full/restricted.tsv" "$old_count" "$x/" >"$x/factor.tsv"
compile domains
"$x/domains" "$obs" "$b/full/restricted.tsv" "$old_count" "$x/"
(cd "$x" && sha256sum -c holdout.sha256 && sha256sum -c adaptive.sha256)
python3 -B "$t/b23_enrich_report.py" "$x" "$root"
