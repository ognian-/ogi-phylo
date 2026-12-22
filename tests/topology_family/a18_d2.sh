#!/usr/bin/env bash
# Native A18 d2. Rebuild the independent input projection from A17
# concurrently with the two native passes. This requires at most two CPUs.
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
pub=$here/../../publication
(cd "$A14_DATA/larch3-A17-B17.qrfvZtIE"
 grep -F '  d2-fixed/all/' "$pub/benchmark-a17-b17.sha256" | sha256sum --quiet -c -)
mkdir -p "$out"
menu=$(awk -F '\t' 'NR>1 && !$5 && !$6 {print $1"/"$2}' "$prior/plan-d2/common.tsv" | paste -sd, -)
flags=(--blocks --interfaces --witnesses --coarsen --spectrum --local-focus 107 --priority "$menu")
(
  python3 -B "$here/a18_d2_capture.py" "$A14_DATA" "$out" > "$out/capture.log"
  python3 -B "$here/a18_d2.py" "$out" --emit > "$out/oracle.log"
  python3 -B "$here/a18_d2_small.py" > "$out/small.log"
) &
checker=$!
trap 'kill "$checker" 2>/dev/null || true' EXIT
if A14_WORK=1000000000 "$here/a14_case.sh" "$tool" d2 produce "$out/stop" "${flags[@]}" \
    > "$out/stop.json" 2> "$out/stop.err"; then
  echo 'expected metered stop' >&2
  exit 1
fi
grep -q 'work limit reached' "$out/stop.err"
test ! -e "$out/stop"
for op in produce verify; do
  "$here/a14_case.sh" "$tool" d2 "$op" "$out/all" "${flags[@]}" > "$out/$op.json"
done
wait "$checker"
trap - EXIT
python3 -B "$here/a18_d2.py" "$out" "$A14_DATA" > "$out/audit.log"
cat "$out/audit.log"
python3 -B "$here/a18_d2_compatible.py" "$out" > "$out/compatible.log"
(cd "$out" && sha256sum --quiet -c "$pub/A18-B18/d2-ledgers.sha256")
