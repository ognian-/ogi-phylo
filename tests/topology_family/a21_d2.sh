#!/usr/bin/env bash
# The native producer and verifier need only the A13 input and the R21 witness.
# Use the frozen A19 geometry and A20 independent calculations for the audit.
set -euo pipefail
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 TOOL NEW_DIR [RESULTS_ROOT] [all|controls|produce|verify|audit]" >&2
  exit 2
fi
tool=$(realpath -e -- "$1")
out=$2
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
A14_DATA=$(realpath -e -- "${3:-${A14_DATA:-$here/../../../ogi-phylo-results}}")
export A14_DATA
unset A13_RUN R21_ARCHIVE
phase=${4:-all}
case "$phase" in
  all|controls|produce|verify|audit) ;;
  *) echo "unknown phase $phase" >&2; exit 2 ;;
esac
prior=$A14_DATA/larch3-A13-B13.Qmik1IPg/run
pub=$here/../../publication
mkdir -p "$out"
menu=$(awk -F '\t' 'NR>1 && !$5 && !$6 {print $1"/"$2}' "$prior/plan-d2/common.tsv" | paste -sd, -)
prior_flags=(--blocks --interfaces --witnesses --coarsen --spectrum --compatible)
flags=("${prior_flags[@]}" --thresholds --single-credit --local-focus 107 --priority "$menu" --memory-mib 3072)
if [[ $phase == all || $phase == controls ]]; then
  if "$here/a14_case.sh" "$tool" d2 produce "$out/no-thresholds" "${prior_flags[@]}" --single-credit \
      --local-focus 107 --priority 313/1 > "$out/no-thresholds.json" 2> "$out/no-thresholds.err"; then
    echo 'expected rejection without --thresholds' >&2
    exit 1
  fi
  grep -q -- '--single-credit extends --thresholds' "$out/no-thresholds.err"
  test ! -e "$out/no-thresholds"
  if A14_WORK=1000000000 "$here/a14_case.sh" "$tool" d2 produce "$out/stop" "${flags[@]}" \
      > "$out/stop.json" 2> "$out/stop.err"; then
    echo 'expected metered stop' >&2
    exit 1
  fi
  grep -q 'work limit reached' "$out/stop.err"
  test ! -e "$out/stop"
  python3 -B "$here/a21_d2_small.py" > "$out/small.log"
  cat "$out/small.log"
fi
for op in produce verify; do
  if [[ $phase == all || $phase == "$op" ]]; then
    A14_WORK=400000000000 "$here/a14_case.sh" "$tool" d2 "$op" "$out/all" "${flags[@]}" > "$out/$op.json"
  fi
done
if [[ $phase == all || $phase == audit ]]; then
  (cd "$A14_DATA/larch3-A19-B19.eMcgLgLA/d2"
   sha256sum --quiet -c "$pub/A19-B19/d2-ledgers.sha256")
  (cd "$A14_DATA/larch3-A20-B20.Y4qyDlQF/d2"
   sha256sum --quiet -c "$pub/A20-B20/d2-ledgers.sha256")
  python3 -B "$here/a21_d2.py" "$A14_DATA" "$out" > "$out/audit.log"
  python3 -B "$here/a21_d2.py" "$A14_DATA" "$out" --tamper > "$out/tamper.log"
  cat "$out/audit.log" "$out/tamper.log"
  (cd "$out" && sha256sum --quiet -c "$pub/A21-B21/d2-ledgers.sha256")
fi
