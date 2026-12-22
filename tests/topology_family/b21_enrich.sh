#!/usr/bin/env bash
# Mounted A19 and B20 archives remain read-only. Use an empty target.
set -euo pipefail
tool=$(realpath -e "$1")
mkdir "$2"
x=$(realpath -e "$2")
t=$(cd "$(dirname "$0")" && pwd)
root=$(realpath -e "${3:-$t/../../../ogi-phylo-results}")
old=$root/larch3-A20-B20.Y4qyDlQF/enrichment
a=$root/larch3-A19-B19.eMcgLgLA
tree=$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb
old_count=$(tail -1 "$old/AB/batches.tsv" |cut -f8)
g++ -O3 -march=native -std=c++20 "$t/b21_enrich.cpp" -o "$x/choose" -lgmpxx -lgmp
"$x/choose" "$a/enrichment/obs.txt" "$old/AB/restricted.tsv" "$old_count" \
    "$old/" "$x/" 3200000 4096 100000 > "$x/reach.tsv"
python3 -B "$t/b21_enrich_physical.py" "$x" "$root"
panel() {
    local tag=$1
    shift
    printf '%s\n' "$a/context/third.q.tsv" "$old/A.tsv" "$old/B.tsv" >"$x/$tag.list"
    for role in "$@"; do printf '%s\n' "$x/$role.tsv" >>"$x/$tag.list"; done
    "$tool" symbolic-topologies "${args[@]}" --menus "$x/$tag.list" --out "$x/$tag" >"$x/$tag.produce.json"
}
args=(--source "$tree" --memory-mib 8192 --work 400000000000 --seconds 3600 --compact)
panel full Na Nb Ua Ub Ra Rb Sa Sb extra
"$tool" verify-symbolic "${args[@]}" --menus "$x/full.list" --result "$x/full" >"$x/full.verify.json"
python3 -B "$t/b21_enrich_paths.py" "$x"
g++ -O3 -march=native -std=c++20 "$t/b21_enrich_audit.cpp" -o "$x/audit" -lgmpxx -lgmp
"$x/audit" "$old/AB/restricted.tsv" "$old_count" "$x/full/restricted.tsv" \
    "$(tail -1 "$x/full/batches.tsv" |cut -f8)" "$x/" >"$x/product.tsv"
# A second matched intervention after full has been frozen.
g++ -O3 -march=native -std=c++20 "$t/b21_enrich_wave.cpp" -o "$x/draw" -lgmpxx -lgmp
full_count=$(tail -1 "$x/full/batches.tsv" |cut -f8)
"$x/draw" "$a/enrichment/obs.txt" "$old/AB/restricted.tsv" "$old_count" \
    "$x/full/restricted.tsv" "$full_count" "$old/" "$x/" 1800000 32768
panel wave Na Nb Ua Ub Ra Rb Sa Sb extra F0 F1 F2 A0 A1 A2
"$tool" verify-symbolic "${args[@]}" --menus "$x/wave.list" --result "$x/wave" >"$x/wave.verify.json"
python3 -B "$t/b21_enrich_report.py" "$x" "$root" full
"$x/audit" "$x/full/restricted.tsv" "$full_count" "$x/wave/restricted.tsv" \
    "$(tail -1 "$x/wave/batches.tsv" |cut -f8)" "$x/" wave >"$x/wave-product.tsv"
python3 -B "$t/b21_enrich_report.py" "$x" "$root" wave
# Independent native check. Five price prefixes in an alternative order.
combine() {
    local output=$1
    shift
    head -1 "$1" >"$output"
    for file in "$@"; do tail -n +2 "$file" >>"$output"; done
}
combine "$x/test-b.tsv" "$old/A.tsv" "$old/B.tsv" "$x/Sb.tsv"
combine "$x/test-a2.tsv" "$x/Na.tsv" "$x/Nb.tsv" "$x/Ua.tsv" "$x/Ub.tsv" \
    "$x/Ra.tsv" "$x/Rb.tsv" "$x/extra.tsv" "$x/A2.tsv"
combine "$x/test-all.tsv" "$x/F0.tsv" "$x/F1.tsv" "$x/F2.tsv" "$x/A0.tsv" "$x/A1.tsv"
printf '%s\n' "$a/context/third.q.tsv" "$x/test-b.tsv" "$x/Sa.tsv" "$x/test-a2.tsv" \
    "$x/test-all.tsv" >"$x/test.list"
"$tool" symbolic-topologies "${args[@]}" --menus "$x/test.list" --update-menu \
    --out "$x/test" >"$x/test.produce.json"
cmp "$x/test/restricted.tsv" "$x/wave/restricted.tsv"
cmp "$x/test/restricted.pb" "$x/wave/restricted.pb"
python3 -B "$t/b21_enrich_report.py" "$x" "$root" test
