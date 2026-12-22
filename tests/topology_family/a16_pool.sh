#!/usr/bin/env bash
# Conditional on the exact founders listed by the two individual acquisition panels.
set -euo pipefail
export LC_ALL=C
if (( $# != 5 )); then
  echo "usage: $0 TOOL RESULTS_ROOT EARLIER_LIST FRESH_LIST NEW_DIR" >&2
  exit 2
fi
tool=$(realpath -e -- "$1")
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
mkdir -- "$5"
out=$(realpath -e -- "$5")
cat -- "$3" "$4" > "$out/pool.list"
[[ $(wc -l < "$out/pool.list") == 121 ]]
flags=(--source "$(head -1 "$out/pool.list")" --founders "$out/pool.list"
       --iterations 2 --memory-mib 5120 --seconds 1200 --work 80000000000)
"$tool" symbolic-topologies "${flags[@]}" --out "$out/both" >"$out/produce.json"
python3 -B "$t/a16_expand_audit.py" "$2" "$out/both" >"$out/audit.tsv" &
checker=$!
"$tool" verify-symbolic "${flags[@]}" --result "$out/both" >"$out/verify.json"
wait "$checker"
