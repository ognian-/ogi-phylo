#!/usr/bin/env bash
# Replay A17 d10. TOOL NEW_DIR [RESULTS_ROOT]. Needs the pinned A16 grammar
# files plus the A15 source tree and the A13 d10 observation fixture.
set -euo pipefail
tool=$(realpath "$1")
mkdir "$2"
out=$(realpath "$2")
here=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "${3:-$here/../../../ogi-phylo-results}")
a16="$root/larch3-A16-B16.MlbTX4vQ"
tree="$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb"
grep -E '  (expansion/run/iterated|acceptance/fresh-iterated|pool/both)/closure.tsv$' \
    "$here/../../publication/benchmark-a16-b16.sha256" | (cd "$a16" && sha256sum --check)
printf '%s\n' "$a16/expansion/run/iterated/closure.tsv" "$a16/acceptance/fresh-iterated/closure.tsv" >"$out/union.list"
run_panel() {
    local name=$1 menu=$2 memory=$3
    shift 3
    local args=(--source "$tree" --menus "$out/$menu.list" --memory-mib "$memory" --seconds 1200 --work 80000000000 "$@")
    "$tool" symbolic-topologies "${args[@]}" --out "$out/$name" >"$out/$name-produce.json"
    "$tool" verify-symbolic "${args[@]}" --result "$out/$name" >"$out/$name-verify.json"
}
run_panel union union 5120
run_panel target union 6144 --iterations 2 --second 65536
printf '%s\n' "$a16/pool/both/closure.tsv" "$out/target/closure.tsv" >"$out/combined.list"
run_panel combined combined 8192
python3 -B "$here/a17_expand_acquire.py" "$a16" "$out" >"$out/acquire.log"
for name in batch1 batch2 batch3; do run_panel "$name" "$name" 5120; done
cmp "$out/batch3/repriced.tsv" "$a16/pool/both/closure.tsv"
python3 -B "$here/a17_expand_report.py" obs "$root" "$out"
g++ -std=c++20 -O3 -march=native -Wall -Wextra "$here/a17_expand_scan.cpp" -o "$out/scan" -lgmpxx -lgmp
scan_panel() {
    local name=$1 grammar=$2 samples=$3 prefix=$4
    local total
    total=$(tail -1 "$out/$name/batches.tsv" | cut -f8)
    "$out/scan" "$out/obs.txt" "$out/$name/$grammar.tsv" "$total" "$out/target/acquired.tsv" "$samples" \
        >"$out/$prefix.tsv" 2>"$out/$prefix.log"
}
scan_panel union repriced 65536 union-screen
scan_panel target closure 0 target-screen
scan_panel combined repriced 0 combined-screen
python3 -B "$here/a17_expand_report.py" collect "$root" "$out"
