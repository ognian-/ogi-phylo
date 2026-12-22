#!/usr/bin/env bash
# Replay the native panels and independent auditors. This is a long research run.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [RESULTS_ROOT [LARCH_DATA]]" >&2
  exit 2
fi
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A16-B16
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
run=$out/replay
prior=$A14_DATA/larch3-A15-B15.PsYgo0iE/founder
held=$A14_DATA/larch3-A16-B16.MlbTX4vQ/founder
mkdir -p "$run" "$out/check" "$out/expansion" "$out/context"
sha256sum -- "$tool" > "$out/tool.sha256"

d6() {
  local mode=$1 step
  local opts=(--regions --distinguish --overlaps --exact-marks --witnesses)
  if [[ $mode == reroot ]]; then opts+=(--reroot); fi
  for step in produce verify; do
    "$t/a14_case.sh" "$tool" d6 "$step" "$run/$mode" "${opts[@]}" >"$run/$mode-$step.json"
  done
  python3 -B "$t/a16_marked.py" "$mode" "$run/$mode" "$out/check" --data "$A14_DATA"
  python3 -B "$t/a16_stems.py" "$A14_DATA" "$run/$mode" --full --workers 4
  for name in marks mark-summary; do
    cmp "$out/check/d6-$name-$mode.tsv" "$tables/d6-$name-$mode.tsv"
  done
}

geometry() {
  local g=$out/geometry
  python3 -B "$t/t16_geometry.py" freeze "$prior" "$held" "$g"
  cmp "$g/lock.tsv" "$tables/t16-geometry-lock.tsv"
  python3 -B "$t/t16_geometry.py" grade "$prior" "$held" "$g"
  python3 -B "$t/t16_check.py" "$prior" "$held" "$g"
  python3 -B "$t/t16_history.py" "$A14_DATA" "$held" "$g"
  python3 -B "$t/t16_pairs.py" "$A14_DATA" "$held" "$g"
  python3 -B "$t/t16_owners.py" "$A14_DATA" "$held" "$g"
}

# By default use the sealed corpus. Fresh acquisition needs the archived
# single-founder and TBR tools in addition to the current native executable.
if [[ ${A16_DISCOVERY:-0} == 1 ]]; then
  held=$out/founder
  bash "$t/t16_founders.sh" "$A14_DATA" "$held" "$out/check" 4
fi
(cd "$held"; sha256sum --quiet -c "$tables/t16-founders.sha256")

# Each group runs under its own work, memory and elapsed-time limits.
# Keep the transfer/sweep processes separate from the largest charts.
bash "$t/a16_d2.sh" "$tool" "$out/d2" "$A14_DATA"
python3 -B "$t/a16_d2_report.py" "$out/d2" "$out/check"
python3 -B "$t/a16_d2_unrestricted.py" "$A14_DATA" "$out/d2/all" "$out/check"
d6 palette
d6 reroot
python3 -B "$t/a16_marked_pilot.py" "$run" "$out/check" --data "$A14_DATA"
cmp "$out/check/d6-mark-pilot.tsv" "$tables/d6-mark-pilot.tsv"
bash "$t/a16_transfer.sh" "$tool" "$out/transfer" "$A14_DATA"
bash "$t/a16_transfer_negative.sh" "$tool" "$out/transfer"
(cd "$out/transfer"; sha256sum --quiet -c "$tables/d10-transfer.sha256")
python3 -B "$t/a16_transfer.py" "$out/transfer" "$out/check" --data "$A14_DATA" --jobs 4
bash "$t/a16_expand.sh" "$tool" "$out/expansion/run" "$A14_DATA"
A16_REPEAT=1 bash "$t/a16_accept.sh" "$tool" "$A14_DATA" "$held" "$out/acceptance" "$out/expansion/run"
python3 -B "$t/a16_expand_audit.py" "$A14_DATA" "$out/expansion/run/iterated" \
  "$out/acceptance/fresh-iterated" > "$out/check/native-closures.tsv"
bash "$t/a16_pool.sh" "$tool" "$A14_DATA" "$out/expansion/run/all.list" \
  "$out/acceptance/donors/fresh-all.list" "$out/pool"
python3 -B "$t/a16_pool_overlap.py" "$out/expansion/run/iterated" "$out/acceptance/fresh-iterated" \
  "$out/pool/both" "$out/pool"
python3 -B "$t/b16_context.py" "$tool" "$out/context/final" "$data"
python3 -B "$t/b16_expansion.py" "$tool" "$out/context/pair" "$out/acceptance/donors/pair"
geometry
(cd "$out"; sha256sum --quiet -c "$pub/benchmark-a16-b16.sha256")
echo "A16/B16 and T16 panels verified"
