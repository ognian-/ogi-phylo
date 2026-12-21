#!/usr/bin/env bash
# Replay the native extensions on pinned research inputs. Python drives
# the literal oracles, archived DAG comparisons and independent audits.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [RESULTS_ROOT [LARCH_DATA]]" >&2
  exit 2
fi
pub=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
t=$pub/../tests/topology_family
tool=$(realpath -e -- "$1")
A14_DATA=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
export A14_DATA
A13_RUN=$A14_DATA/larch3-A13-B13.Qmik1IPg/run
R21_ARCHIVE=$A14_DATA/larch3-r21.e5SIe8JE
export A13_RUN R21_ARCHIVE
data=$(realpath -e -- "${4:-$HOME/matsen/larch/data}")
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd "$pub/.."
prior=$A14_DATA/larch3-A14-B14.nva7PCJK/replay
run=$out/replay
check=$run/check
tables=$pub/A15-B15
mkdir -p "$check" "$out/transfer"
sha256sum -- "$tool" >"$out/tool.sha256"

d2() {
  "$t/a15_d2.sh" "$tool" "$out/d2/new"
  python3 -B "$t/a15_d2_report.py" "$A14_DATA" "$out/d2/new" "$check"
  for name in bounds implications interfaces pairs; do
    cmp "$check/d2-$name.tsv" "$tables/d2-$name.tsv"
  done
}
d6() {
  local mode=$1 step
  local opts=(--regions --distinguish --overlaps)
  if [[ $mode == reroot ]]; then opts+=(--reroot); fi
  for step in produce verify; do
    "$t/a14_case.sh" "$tool" d6 "$step" "$run/$mode" "${opts[@]}" >"$run/$mode-$step.json"
  done
  python3 -B "$t/a15_marked.py" "$prior" "$run/$mode" --data "$A14_DATA"
  python3 -B "$t/a15_stems.py" "$prior/$mode" "$run/$mode" --data "$A14_DATA"
}
transfer() {
  local dir=$out/transfer/final
  "$t/a15_transfer.sh" "$tool" "$dir" --bundles
  (cd "$dir"; sha256sum --quiet -c "$tables/d10-transfer.sha256")
  python3 -B "$t/a15_transfer.py" "$dir" "$check" --bundles --data "$A14_DATA" --jobs 4
  python3 -B "$t/a15_transfer_replay.py" "$tool" "$dir"
  for f in "$check"/d10-transfer*.tsv; do cmp "$f" "$tables/${f##*/}"; done
}
grammars() {
  python3 -B "$t/a15_marked_oracle.py"
  python3 -B "$t/a15_exchange.py" "$tool" "$run/exchange" --archive "$A14_DATA" --a14 "$prior"
  python3 -B "$t/b15_suffix.py" "$tool" "$run/suffix" "$data"
  python3 -B "$t/b15_lift.py" "$tool" "$run/lift-final" "$data"
  cmp "$run/lift-final/local-summary.tsv" "$tables/b15-lift-local.tsv"
  python3 -B "$t/b15_suffix_context.py" "$data" > "$check/b15-suffix-context.tsv"
  cmp "$check/b15-suffix-context.tsv" "$tables/b15-suffix-context.tsv"
}

# Independent panels write to separate destinations. Each job fails closed.
pids=()
for task in d2 palette reroot transfer grammars; do
  (
    case $task in
      palette|reroot) d6 "$task" ;;
      *) "$task" ;;
    esac
  ) >"$out/$task.log" 2>&1 &
  pids+=("$!")
done
rc=0
for job in "${pids[@]}"; do wait "$job" || rc=1; done
if (( rc )); then echo "Panel failed. See $out/*.log" >&2; exit 1; fi

(cd "$out"; sha256sum --quiet -c "$pub/benchmark-a15-b15.sha256")
python3 -B "$t/a15_events.py" "$prior" "$run" "$check" --data "$A14_DATA"
python3 -B "$t/a15_d6_report.py" "$prior" "$run" "$check"
python3 -B "$t/a15_stem_witness.py" "$A14_DATA" "$prior" "$run" "$check/d6-stem-witnesses.tsv"
for f in "$check"/d6-*.tsv; do cmp "$f" "$tables/${f##*/}"; done
echo "A15/B15 native panels and audits verified"

# Discovery uses the pinned single-founder and TBR tools for historical comparison.
if [[ ${A15_DISCOVERY:-0} == 1 ]]; then
  b=$prior/larch3
  f=$out/founder
  d=$out/discovery
  bash "$t/a15_founders.sh" "$b" "$A14_DATA" "$f" "$d"
  (cd "$f"; sha256sum --quiet -c "$tables/d10-founder.sha256")
  p=$t/a15_temporal
  python3 -B "$p.py" "$A14_DATA" "$d"
  python3 -B "${p}_witness.py" "$A14_DATA" "$d"
  python3 -B "${p}_windows.py" "$A14_DATA" "$d"
  python3 -B "${p}_donors.py" "$A14_DATA" "$d" --native "$b"
  python3 -B "${p}_rights.py" "$A14_DATA" "$d" --founders "$f"
  python3 -B "${p}_cross.py" "$A14_DATA" "$f" "$d" "$b"
  python3 -B "${p}_actions.py" "$f" "$d"
  for file in "$tables"/{d10-founder*,temporal-*}; do cmp "$file" "$d/${file##*/}"; done
  echo "A15 discovery panels verified"
fi
