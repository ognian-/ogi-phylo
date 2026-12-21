#!/usr/bin/env bash
# Independent checks of a full A12 run, or just one policy and panel.
set -euo pipefail
export LC_ALL=C
if (( $# != 6 && $# != 8 )); then
  echo "usage: $0 R21_ARCHIVE A4_RUN A7_RUN A11_RUN A12_RUN OUT_DIR [POLICY CASE]" >&2
  exit 2
fi
tests=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
archive=$1
a4=$2
a7=$3
prior=$4
run=$5
out=$6
audit() {
  local policy=$1 panel=$2 current=$run dir=$out/$1/$2
  if [[ $policy != main ]]; then current=$run/$policy; fi
  local args=("$archive" "$a7" "$prior" "$current")
  echo "Checking $policy $panel"
  python3 -B "$tests/continued.py" "${args[@]}" --case "$panel" --output "$dir"
  python3 -B "$tests/resumed_prices.py" --continued "${args[@]}" --case "$panel" --output "$dir"
  python3 -B "$tests/resumed_common.py" --continued "${args[@]}" "$dir" --case "$panel"
  if [[ $panel == d10 ]]; then
    python3 -B "$tests/resumed_tracking.py" --continued "$a4" "$a7" "$prior" "$current" "$dir/tracking"
  fi
  if [[ $panel == d6 && $policy == main ]]; then
    python3 -B "$tests/conditional_local.py" "$archive" "$prior" "$current" "$dir"
  fi
}
if (( $# == 8 )); then
  audit "$7" "$8"
  exit
fi
for panel in d2 d5 d6 d7 d8 d10; do audit main "$panel"; done
for policy in sample support joint; do audit "$policy" d2; done
for policy in first second balanced fixed split chart; do audit "$policy" d10; done
