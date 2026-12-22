#!/usr/bin/env bash
# Native A16 reconstruction followed by the junction cover and four
# restricted charts. The independent solver reads only the pinned premises.
set -euo pipefail
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 TOOL NEW_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
tool=$(realpath -e -- "$1")
out=$2
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
A14_DATA=$(realpath -e -- "${3:-${A14_DATA:-$here/../../../ogi-phylo-results}}")
export A14_DATA
unset A13_RUN R21_ARCHIVE
prior=$A14_DATA/larch3-A13-B13.Qmik1IPg/run
mkdir -p "$out"
menu=$(awk -F '\t' 'NR>1 && !$5 && !$6 {print $1"/"$2}' "$prior/plan-d2/common.tsv" | paste -sd, -)
python3 -B "$here/a17_d2_small.py" > "$out/small.log"
python3 -B "$here/a17_d2.py" "$A14_DATA" --emit "$out/oracle.json" > "$out/oracle.log" &
checker=$!
trap 'kill "$checker" 2>/dev/null || true' EXIT
for op in produce verify; do
  "$here/a14_case.sh" "$tool" d2 "$op" "$out/all" --blocks --interfaces \
    --witnesses --coarsen --local-focus 107 --priority "$menu" > "$out/$op.json"
done
wait "$checker"
trap - EXIT
python3 -B "$here/a17_d2.py" "$A14_DATA" "$out/all" --read "$out/oracle.json" > "$out/audit.log"
cat "$out/audit.log"
