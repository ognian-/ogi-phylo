#!/usr/bin/env bash
# Replay one A13 plan or the complete panel, including named witnesses
# and historical labels. Audit d6 responses separately with a13_response.py.
# Write only to new audit directories.
set -euo pipefail
export LC_ALL=C
if (( $# != 6 && $# != 8 )); then
  echo "usage: $0 R21_ARCHIVE A4_RUN A7_RUN A12_RUN A13_RUN OUT_DIR [POLICY CASE]" >&2
  exit 2
fi
tests=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
archive=$1
a4=$2
a7=$3
prior=$4
run=$5
out=$6
policies=()
panels=()
d10=()
register() {
  local policy=$1 panel=$2 current=$run dir=$out/$1/$2
  if [[ $policy != main ]]; then current=$run/$policy; fi
  mkdir -p -- "$out/$policy"
  mkdir -- "$dir"
  policies+=("$policy")
  panels+=("$panel")
  if [[ $panel == d10 ]]; then
    if (( ${#d10[@]} )); then d10+=(--also); fi
    d10+=("$current" "$dir")
  fi
}
audit() {
  local policy=$1 panel=$2 current=$run dir=$out/$1/$2
  if [[ $policy != main ]]; then current=$run/$policy; fi
  local args=(--a13 "$archive" "$a7" "$prior" "$current")
  echo "Checking $policy $panel"
  python3 -B "$tests/continued.py" "${args[@]}" --case "$panel" --output "$dir"
  python3 -B "$tests/resumed_prices.py" "${args[@]}" --case "$panel" --output "$dir"
  if [[ $panel != d10 ]]; then
    python3 -B "$tests/resumed_common.py" "${args[@]}" "$dir" --case "$panel"
  fi
}
if (( $# == 8 )); then
  register "$7" "$8"
else
  shopt -s nullglob
  register main d10
  for plan in "$run"/*/target-d10; do
    policy=${plan%/*}
    register "${policy##*/}" d10
  done
  for panel in d2 d5 d6 d7 d8; do register main "$panel"; done
  for plan in "$run"/*/plan-d[25678]; do
    policy=${plan%/*}
    register "${policy##*/}" "${plan##*-}"
  done
fi

workers=${A13_AUDIT_JOBS:-4}
[[ $workers =~ ^[1-9][0-9]*$ ]] || { echo "Invalid A13_AUDIT_JOBS" >&2; exit 2; }
active=0
failed=0
collect() {
  if ! wait -n; then failed=1; fi
  active=$((active - 1))
}
launch() {
  if (( active >= workers )); then collect; fi
  "$@" &
  active=$((active + 1))
}
# The most expensive counts involve the same inputs for every d10 policy.
# Reuse them within a single process, with no external cache to trust.
if (( ${#d10[@]} )); then
  launch python3 -B "$tests/resumed_common.py" --a13 "$archive" "$a7" "$prior" --case d10 "${d10[@]}"
fi
for i in "${!policies[@]}"; do
  policy=${policies[i]}
  panel=${panels[i]}
  current=$run
  if [[ $policy != main ]]; then current=$run/$policy; fi
  dir=$out/$policy/$panel
  launch audit "$policy" "$panel"
  # Both extra checks use raw native evidence, independent of the ledgers above.
  plan=plan-$panel
  if [[ $panel == d10 ]]; then
    plan=target-d10
    launch python3 -B "$tests/resumed_tracking.py" --a13 "$a4" "$a7" "$prior" "$current" "$dir/tracking"
  fi
  if [[ -f $current/$plan/absence.tsv ]]; then
    launch python3 -B "$tests/a13_d10_absence.py" "$archive" "$a7" "$prior" "$current" "$dir/absence.tsv" --case "$panel"
  fi
done
while (( active )); do collect; done
exit "$failed"
