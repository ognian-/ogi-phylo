#!/usr/bin/env bash
# Independent research pass using A20's rerooted d6 receipts.
set -euo pipefail
export LC_ALL=C
if (( $# < 1 || $# > 2 )); then
  echo "usage: $0 NEW_OUTPUT_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
certificates=$here/../../publication/A21-B21
(cd "$data" && sha256sum --quiet -c "$certificates/d6-inputs.sha256")
mkdir -- "$1"
out=$(realpath -e -- "$1")
python3 -B "$here/a21_marked_control.py" >"$out/control.log"
python3 -B "$here/a21_marked.py" "$out/acquire" --data "$data" >"$out/produce.log"
python3 -B "$here/a21_marked_audit.py" "$out/acquire" --data "$data" >"$out/audit.log"
python3 -B "$here/a21_marked_prices.py" "$out/acquire" "$out/tables" --data "$data" >"$out/prices.log"
python3 -B "$here/a21_marked_pair.py" "$out/tables" --check-stem --data "$data" >"$out/coupled.log"
python3 -B "$here/a21_marked_verify.py" "$out/acquire" "$out/tables" --data "$data" >"$out/verify.log"
(cd "$out" && sha256sum --quiet -c "$certificates/d6-marked.sha256")
for f in "$out"/tables/d6-*.tsv; do cmp "$f" "$certificates/${f##*/}"; done
cat "$out/tables/d6-final.tsv"
