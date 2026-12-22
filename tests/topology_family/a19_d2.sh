#!/usr/bin/env bash
# The Python reconstruction uses only the prior premises and is independent
# of the new native producer and verifier. At most two active workers.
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
(cd "$A14_DATA/larch3-A18-B18.gDtsiCTc/d2"
 sha256sum --quiet -c "$pub/A18-B18/d2-ledgers.sha256")
mkdir -p "$out"
menu=$(awk -F '\t' 'NR>1 && !$5 && !$6 {print $1"/"$2}' "$prior/plan-d2/common.tsv" | paste -sd, -)
flags=(--blocks --interfaces --witnesses --coarsen --spectrum --compatible
       --local-focus 107 --priority "$menu" --memory-mib 2048)
(
  python3 -B "$here/a19_d2_capture.py" "$A14_DATA" "$out" > "$out/capture.log"
  python3 -B "$here/a19_d2.py" "$A14_DATA" "$out" > "$out/oracle.log"
  python3 -B "$here/a19_d2_signed.py" "$out" > "$out/signed.log"
  python3 -B "$here/a19_d2_small.py" > "$out/small.log"
  python3 -B "$here/a19_d2_low.py" "$A14_DATA" "$out" > "$out/low.log"
  python3 -B "$here/a19_d2_adaptive.py" "$out" > "$out/adaptive.log"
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
  A14_WORK=400000000000 "$here/a14_case.sh" "$tool" d2 "$op" "$out/all" "${flags[@]}" > "$out/$op.json"
done
wait "$checker"
trap - EXIT
python3 -B "$here/a19_d2_verify.py" "$A14_DATA" "$out" > "$out/audit.log"
python3 -B "$here/a19_d2_verify.py" "$A14_DATA" "$out" --tamper > "$out/tamper.log"
cat "$out/audit.log" "$out/tamper.log"
(cd "$out" && sha256sum --quiet -c "$pub/A19-B19/d2-ledgers.sha256")
