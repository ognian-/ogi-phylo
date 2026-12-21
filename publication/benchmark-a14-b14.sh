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
check=$out/check
mkdir -- "$check"
sha256sum -- "$tool" >"$out/tool.sha256"

"$t/a14_sweep.sh" "$tool" "$out/sweep"
"$t/a14_sweep_replay.sh" "$tool" "$out/negative-sweep"
"$t/a14_blocks.sh" "$tool" "$out/blocks"
"$t/a14_sweep_amended.sh" "$tool" "$out/sweep"
"$t/a14_nested.sh" "$tool" "$out"
"$t/a14_nested_replay.sh" "$tool" "$out/reroot"
"$t/a14_transfer.sh" "$tool" "$out/transfer"
python3 -B "$t/a14_transfer_replay.py" "$tool"
python3 -B "$t/a14_exchange.py" "$tool" "$out/exchange" --archive "$A14_DATA"
for m in moments suffix; do
  python3 -B "$t/b14_$m.py" "$tool" "$out/$m" "$data"
done
(cd -- "$out"; sha256sum --quiet -c "$pub/benchmark-a14-b14.sha256")

python3 -B "$t/a14_regions.py" "$R21_ARCHIVE" "$A13_RUN/plan-d2" "$out/blocks/d2" --case d2
for path in blocks/d2 sweep/908 sweep/all; do
  python3 -B "$t/a14_blocks.py" "$A14_DATA" "$out/$path"
done
python3 -B "$t/a14_blocks_report.py" "$out/blocks" "$check/blocks"
python3 -B "$t/a14_sweep.py" "$out/sweep" "$check/sweep" --data "$A14_DATA"
python3 -B "$t/a14_sweep.py" "$out/sweep" "$check/sweep" --amended --data "$A14_DATA"
python3 -B "$t/a14_sweep_closure.py" "$out/sweep" "$check/sweep" --data "$A14_DATA"
for m in palette reroot; do
  opts=(--case d6 --events)
  if [[ $m == reroot ]]; then opts+=(--reroot); fi
  python3 -B "$t/a14_regions.py" "$R21_ARCHIVE" "$A13_RUN/all/plan-d6" "$out/$m" "${opts[@]}"
done
python3 -B "$t/a14_nested.py" "$A14_DATA" "$out" "$check/nested"
python3 -B "$t/a14_transfer.py" "$out/transfer" "$check/transfer" --data "$A14_DATA"
python3 -B "$t/a14_transfer.py" --targeted "$out/transfer" "$check/transfer" --data "$A14_DATA"
for f in "$check"/{blocks,nested,sweep,transfer}/*.tsv; do
  cmp "$f" "$pub/A14-B14/${f##*/}"
done
cmp "$out/moments/moments.tsv" "$pub/A14-B14/b14-moments.tsv"
echo "A14/B14 campaign verified"
