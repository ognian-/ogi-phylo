#!/usr/bin/env bash
# Produce and verify both exterior tests on the same d6 input.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL EXISTING_PARENT_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$(realpath -e -- "$2")
for mode in palette reroot; do
  test ! -e "$out/$mode"
  opts=(--regions)
  if [[ $mode == reroot ]]; then opts+=(--reroot); fi
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d6 "$step" "$out/$mode" "${opts[@]}" >"$out/$mode-$step.json"
  done
done
