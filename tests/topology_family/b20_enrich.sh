#!/usr/bin/env bash
# New, private output directory. A19 inputs stay immutable.
set -euo pipefail
tool=$(realpath -e "$1")
mkdir "$2"
x=$(realpath -e "$2")
t=$(cd "$(dirname "$0")" && pwd)
root=$(realpath -e "${3:-$t/../../../ogi-phylo-results}")
a="$root/larch3-A19-B19.eMcgLgLA"
tree="$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb"
old=$(tail -1 "$a/enrichment/third/batches.tsv" | cut -f8)
g++ -O3 -march=native -std=c++20 "$t/b20_enrich.cpp" -o "$x/choose" -lgmpxx -lgmp
g++ -O3 -march=native -std=c++20 "$t/b20_enrich_audit.cpp" -o "$x/audit" -lgmpxx -lgmp
"$x/choose" "$a/enrichment/obs.txt" "$a/enrichment/third/closure.tsv" "$old" "$x/" \
    1800000 131072 >"$x/packages.tsv"
panel() {
    local tag=$1
    shift
    printf '%s\n' "$a/context/third.q.tsv" >"$x/$tag.list"
    for role in "$@"; do printf '%s\n' "$x/$role.tsv" >>"$x/$tag.list"; done
    "$tool" symbolic-topologies "${args[@]}" --menus "$x/$tag.list" --out "$x/$tag" >"$x/$tag.produce.json"
}
args=(--source "$tree" --memory-mib 8192 --work 400000000000 --seconds 3600 --compact)
panel AB A B
"$tool" symbolic-topologies "${args[@]}" --menus "$x/AB.list" --update-menu \
    --out "$x/updates" >"$x/updates.produce.json"
"$tool" verify-symbolic "${args[@]}" --menus "$x/AB.list" --update-menu \
    --result "$x/updates" >"$x/updates.verify.json"
cmp "$x/updates/restricted.tsv" "$x/AB/restricted.tsv"
cmp "$x/updates/restricted.pb" "$x/AB/restricted.pb"
"$x/audit" "$a/context/third.q.tsv" "$old" "$x/AB/restricted.tsv" \
    "$(tail -1 "$x/AB/batches.tsv" |cut -f8)" "$x/" >"$x/product.tsv"
panel left A
panel right B
panel old
python3 -B "$t/b20_enrich_controls.py" "$tool" "$x/checks" >"$x/checks.json"
python3 -B "$t/b20_enrich_report.py" "$x" "$root"
