#!/usr/bin/env bash
# Standalone B24 campaigns share all pricing and one native chart.
set -euo pipefail
tool=$(realpath -e "$1")
mkdir "$2"
x=$(realpath -e "$2")
t=$(cd "$(dirname "$0")" && pwd)
root=$(realpath -e "${3:-$t/../../../ogi-phylo-results}")
a=$root/larch3-A19-B19.eMcgLgLA
b=$root/larch3-A23-B23.7YViPMG3/enrichment
obs=$a/enrichment/obs.txt
tree=$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb
count() { tail -1 "$1/batches.tsv" |cut -f8; }
compile() {
    g++ "${3:--O3}" -march=native -std=c++20 "$t/b24_$1.cpp" -o "$x/$2" -lgmpxx -lgmp
}
prior=("$obs" "$b/full/restricted.tsv" "$(count "$b/full")" "$b/wave/restricted.tsv" "$(count "$b/wave")" "$x/")
printf '%s\n' "$b/full/restricted.tsv" "$b"/{dormant,S,V,J,K,M}.tsv > "$x/old.list"
cp "$t/b24_enrich_protocol.txt" "$x/protocol.txt"
(cd "$x" && sha256sum protocol.txt >lock.sha256)
compile enrich_draw draw
"$x/draw" "${prior[@]}" 11460115 8000000 >"$x/inventory.tsv"
compile cross_domains domains
"$x/domains" "$obs" "$b/wave/restricted.tsv" "$(count "$b/wave")" "$x/"
compile enrich_select select
"$x/select" "${prior[@]}" 3200000
(cd "$x" && sha256sum -c lock.sha256 && sha256sum lock.sha256 inventory.tsv domains.tsv stale-prices.tsv \
   fresh-prices.tsv stale.tsv fresh.tsv pricing.tsv mixing.tsv residual.tsv selection.tsv workspace.tsv \
   offers.tsv origins.tsv dormant.tsv claims.tsv rights.tsv >holdout.sha256)
printf '%s\n' "$b/wave/restricted.tsv" "$x/dormant.tsv" "$x/claims.tsv" >"$x/full.list"
args=(--source "$tree" --memory-mib 5120 --work 400000000000 --seconds 7200 --compact)
"$tool" symbolic-topologies "${args[@]}" --menus "$x/full.list" --out "$x/full" >"$x/full.produce.json"
"$tool" verify-symbolic "${args[@]}" --menus "$x/full.list" --result "$x/full" >"$x/full.verify.json"
compile enrich_audit audit -O2
"$x/audit" "$b/wave/restricted.tsv" "$(count "$b/wave")" "$x/full/restricted.tsv" "$(count "$x/full")" \
    "$x/" >"$x/product.tsv"
python3 -B "$t/b24_enrich_physical.py" "$x" "$root"
# Post hoc obstruction at active index 134, identified after the draw.
compile cross_witness witness -O1
"$x/witness" "$b/full/restricted.tsv" "$b/wave/restricted.tsv" "$x/" 134
(cd "$x" && sha256sum -c holdout.sha256)
python3 -B "$t/b24_enrich_report.py" "$x" "$root"
