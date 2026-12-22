#!/usr/bin/env bash
# TOOL NEW_DIR [RESULTS_ROOT]. Archive the reprice before issuing the next
# menu. The A18 and A17 data are immutable inputs to the separate checks.
set -euo pipefail
tool=$(realpath -e "$1")
mkdir "$2"
out=$(realpath -e "$2")
here=$(cd "$(dirname "$0")" && pwd)
root=$(realpath -e "${3:-$here/../../../ogi-phylo-results}")
a18="$root/larch3-A18-B18.gDtsiCTc"
a17="$root/larch3-A17-B17.qrfvZtIE"
tree="$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb"
m="$a18/pool/panel-640"
grep '  pool/panel-640/\(closure.tsv\|batches.tsv\|RESULT.json\)$' "$here/../../publication/benchmark-a18-b18.sha256" | (cd "$a18" && sha256sum --check)
grep '  acceptance/joint-result/repriced.tsv$' "$here/../../publication/benchmark-a17-b17.sha256" | (cd "$a17" && sha256sum --check)
python3 -B "$here/a17_expand_report.py" obs "$root" "$out"
cmp "$out/obs.txt" "$a18/acceptance/obs.txt"
for arm in '' _audit _lift _distance; do
    g++ -std=c++20 -O2 -march=native -Wall -Wextra -Werror "$here/a19_enrich$arm.cpp" -lgmpxx -lgmp -o "$out/check$arm"
done
base=$(tail -1 "$m/batches.tsv" | cut -f8)
"$out/check" "$out/obs.txt" "$m/closure.tsv" "$base" "$out/" 6000000 8192 >"$out/discovery.log"
printf '%s\n' "$m/closure.tsv" "$out"/{flat,recovered,dormant,uphill}.tsv > "$out/first.list"
panel() {
    local tag=$1 menu=$2 limit=$3
    shift 3
    local args=(--source "$tree" --menus "$out/$menu.list" --memory-mib 8192 --work "$limit" --seconds 1800 "$@")
    "$tool" symbolic-topologies "${args[@]}" --out "$out/$tag" >"$out/$tag-produce.json"
    "$tool" verify-symbolic "${args[@]}" --result "$out/$tag" >"$out/$tag-verify.json"
}
panel first first 160000000000
panel compact first 160000000000 --compact
final=$(tail -1 "$out/first/batches.tsv" | cut -f8)
"$out/check_audit" "$out/obs.txt" "$m/closure.tsv" "$base" "$final" "$out/"
printf '%s\n' "$out/first/repriced.tsv" >"$out/wave.list"
panel wave wave 300000000000 --iterations 2 --second 262144
printf '%s\n' "$out/wave/closure.tsv" >"$out/third.list"
panel third third 400000000000 --iterations 2 --second 1048576
python3 -B "$here/a19_enrich_lift.py" "$root" "$out" "$out/check_lift"
"$out/check_distance" "$out/obs.txt" "$m/closure.tsv" "$base" >"$out/d10-enrich-distance.tsv" 2>"$out/distance.log"
python3 -B "$here/a19_enrich_report.py" "$root" "$out"
