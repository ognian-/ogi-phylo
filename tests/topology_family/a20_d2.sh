#!/usr/bin/env bash
# One active worker. The native producer and verifier take the A13 input.
# Independent checks use the frozen A19 panel and full policy enumeration.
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
(cd "$A14_DATA/larch3-A19-B19.eMcgLgLA/d2"
 sha256sum --quiet -c "$pub/A19-B19/d2-ledgers.sha256")
mkdir -p "$out"
menu=$(awk -F '\t' 'NR>1 && !$5 && !$6 {print $1"/"$2}' "$prior/plan-d2/common.tsv" | paste -sd, -)
prior_flags=(--blocks --interfaces --witnesses --coarsen --spectrum)
flags=("${prior_flags[@]}" --compatible --thresholds --local-focus 107 --priority "$menu" --memory-mib 3072)
if "$here/a14_case.sh" "$tool" d2 produce "$out/no-compatible" "${prior_flags[@]}" --thresholds \
    --local-focus 107 --priority 313/1 > "$out/no-compatible.json" 2> "$out/no-compatible.err"; then
  echo 'expected rejection without --compatible' >&2
  exit 1
fi
grep -q -- '--thresholds extends --compatible' "$out/no-compatible.err"
test ! -e "$out/no-compatible"
if A14_WORK=1000000000 "$here/a14_case.sh" "$tool" d2 produce "$out/stop" "${flags[@]}" \
    > "$out/stop.json" 2> "$out/stop.err"; then
  echo 'expected metered stop' >&2
  exit 1
fi
grep -q 'work limit reached' "$out/stop.err"
test ! -e "$out/stop"
python3 -B "$here/a20_d2_small.py" > "$out/small.log"
for op in produce verify; do
  A14_WORK=400000000000 "$here/a14_case.sh" "$tool" d2 "$op" "$out/all" "${flags[@]}" > "$out/$op.json"
done
python3 -B "$here/a20_d2.py" "$A14_DATA" "$out" > "$out/audit.log"
python3 -B "$here/a20_d2.py" "$A14_DATA" "$out" --tamper > "$out/tamper.log"
python3 -B "$here/a20_d2_direct.py" "$A14_DATA" "$out" > "$out/direct.log"
for mode in once sites absent; do
  python3 -B "$here/a20_d2_once.py" "$A14_DATA" "$out" --mode "$mode" > "$out/$mode.log"
done
cat "$out/small.log" "$out/audit.log" "$out/tamper.log" "$out/direct.log"
(cd "$out" && sha256sum --quiet -c "$pub/A20-B20/d2-ledgers.sha256")
