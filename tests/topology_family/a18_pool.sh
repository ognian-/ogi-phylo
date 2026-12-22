#!/usr/bin/env bash
# Replay after the A18 founder, walk, acceptance and expansion panels.
set -euo pipefail
if (( $# != 3 )); then
  echo "usage: $0 TOOL RESULTS_ROOT A18_RUN" >&2
  exit 2
fi
tool=$(realpath -e "$1")
root=$(realpath -e "$2")
run=$(realpath -e "$3")
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
out=$run/pool
mkdir "$out"
source=$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb
python3 -B "$here/a18_pool.py" "$root" "$run" "$out"
for hi in 629 640; do
  args=(--source "$source" --menus "$out/panel-$hi.list" --memory-mib 8192 --work 120000000000 --seconds 1800)
  if [[ $hi == 640 ]]; then args+=(--iterations 2 --second 131072); fi
  "$tool" symbolic-topologies "${args[@]}" --out "$out/panel-$hi" >"$out/$hi-produce.json"
  "$tool" verify-symbolic "${args[@]}" --result "$out/panel-$hi" >"$out/$hi-verify.json"
  cat "$out/panel-$hi/batches.tsv"
done
python3 -B "$here/a18_pool_audit.py" "$run" "$root/larch3-A17-B17.qrfvZtIE"
g++ -std=c++20 -O3 -march=native -Wall -Wextra "$here/a17_expand_scan.cpp" -o "$out/scan" -lgmpxx -lgmp
total=$(tail -1 "$out/panel-640/batches.tsv" | cut -f8)
"$out/scan" "$run/acceptance/obs.txt" "$out/panel-640/closure.tsv" "$total" - 0 >"$out/last-screen.tsv" 2>"$out/last-screen.log"
cat "$out/last-screen.tsv"
"$run/expansion/check_screen" "$run/acceptance/obs.txt" "$out/panel-640/closure.tsv" "$total" >"$out/last-adjacent.tsv" 2>"$out/last-adjacent.log"
cat "$out/last-adjacent.tsv"
