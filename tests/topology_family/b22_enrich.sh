#!/usr/bin/env bash
# Standalone acquisition. Production and verification use an unchanged
# Larch3. The proposal and language paths are independent research code.
set -euo pipefail
tool=$(realpath -e "$1")
mkdir "$2"
x=$(realpath -e "$2")
t=$(cd "$(dirname "$0")" && pwd)
root=$(realpath -e "${3:-$t/../../../ogi-phylo-results}")
a=$root/larch3-A19-B19.eMcgLgLA
y=$root/larch3-A20-B20.Y4qyDlQF/enrichment
w=$root/larch3-A21-B21.zMYXFzug/enrichment
obs=$a/enrichment/obs.txt
tree=$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb
old_count=$(tail -1 "$w/wave/batches.tsv" |cut -f8)
compile() {
    g++ -O3 -march=native -std=c++20 "$t/b22_enrich_$1.cpp" -o "$x/$1" -lgmpxx -lgmp
}
compile freeze
"$x/freeze" "$obs" "$w/wave/restricted.tsv" "$old_count" 6000000 "$x/bank.tsv" >"$x/freeze.tsv"
cp "$t/b22_enrich_protocol.txt" "$x/protocol.txt"
(cd "$x" && sha256sum bank.tsv freeze.tsv protocol.txt >lock.sha256)
mkdir -p "$x"/{P,U,N,B}
compile pairs
(cd "$x" && sha256sum -c lock.sha256)
"$x/pairs" "$obs" "$w/wave/restricted.tsv" "$old_count" "$y/" "$w/" "$x/" 9000000
cp "$t/b22_enrich_coverage.txt" "$x/coverage.txt"
(cd "$x" && sha256sum coverage.txt >coverage.sha256)
compile coverage
"$x/coverage" "$obs" "$w/wave/restricted.tsv" "$old_count" "$y/" "$w/" "$x/"
python3 -B "$t/b22_enrich_physical.py" "$x" "$root"
compile receiver
"$x/receiver" "$obs" "$w/wave/restricted.tsv" "$old_count" "$y/" "$w/" "$x/" 32768 600000
(cd "$x" && sha256sum -c lock.sha256)
# Native construction
printf '%s\n' "$a/context/third.q.tsv" "$y/A.tsv" "$y/B.tsv" >"$x/full.list"
for role in Na Nb Ua Ub Ra Rb Sa Sb extra F0 F1 F2 A0 A1 A2; do
    printf '%s\n' "$w/$role.tsv" >>"$x/full.list"
done
for role in P/A P/B U/A U/B N/A N/B B/A B/B L R J D E; do
    printf '%s\n' "$x/$role.tsv" >>"$x/full.list"
done
args=(--source "$tree" --memory-mib 5120 --work 400000000000 --seconds 3600 --compact)
"$tool" symbolic-topologies "${args[@]}" --menus "$x/full.list" --out "$x/full" >"$x/full.produce.json"
# Independent audits
compile audit
"$x/audit" "$w/wave/restricted.tsv" "$old_count" "$x/full/restricted.tsv" \
    "$(tail -1 "$x/full/batches.tsv" |cut -f8)" "$x/" >"$x/product.tsv"
"$tool" verify-symbolic "${args[@]}" --menus "$x/full.list" --result "$x/full" >"$x/full.verify.json"
python3 -B "$t/b22_enrich_report.py" "$x" "$root"
# Post-hoc cross-package check. Only two new rules extend the old menu.
python3 -B "$t/b22_enrich_switch.py" "$x" find
head -18 "$x/full.list" >"$x/switch/menu.list"
echo "$x/switch/two.tsv" >>"$x/switch/menu.list"
"$tool" symbolic-topologies "${args[@]}" --menus "$x/switch/menu.list" \
    --out "$x/switch/native" >"$x/switch/produce.json"
"$x/audit" isolate "$x/full/restricted.tsv" "$(tail -1 "$x/full/batches.tsv"|cut -f8)" "$x/"
python3 -B "$t/b22_enrich_switch.py" "$x" check
