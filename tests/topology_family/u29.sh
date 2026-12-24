#!/usr/bin/env bash
# Classical proof, physical and grammar exchange. No optimizer on replay.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
mode=run
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
if (( $# != 2 )); then
    echo "usage: $0 [--check|--audit] UNIFIED_DIR RESULTS_ROOT" >&2
    exit 2
fi
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A29-B29
data=$(realpath -e -- "$2")
src=$data/larch3-A29-B29.mhdFDpuN/unified
py=${PYTHON:-python3}
solve=${A29_FIT_PYTHON:-$py}
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
if [[ $mode == run ]]; then mkdir -- "$1"; fi
run=$(realpath -e -- "$1")
verify() {
    (cd -- "$1" && sha256sum --quiet -c "$tables/u29-receipts.sha256")
}
if [[ $mode != run ]]; then
    src=$run
    verify "$src"
    if [[ $mode == audit ]]; then
        run=$work/unified
        mkdir "$run"
    fi
fi
if [[ $mode != check ]]; then
    cp "$t/u29_protocol.txt" "$run/registered.txt"
    "$py" -B "$t/u29_exchange.py" "$run/transfer" "$data"
    "$py" -B "$t/u29_return.py" "$run/return" "$data" "$run/transfer"
    "$py" -B "$t/u29_feedback.py" "$run/feedback" "$data" "$run/transfer"
    # Frozen dual receipts are verified by integer arithmetic. Refit is
    # optional, including for a new acquisition on the same archives.
    if [[ $mode == run && ${A29_REFIT:-0} == 1 ]]; then
        "$solve" -B "$t/u29_hub.py" "$run/hub" "$data" "$run/transfer" --fit
        "$solve" -B "$t/u29_cycle.py" "$run/cycle" "$data" "$run" --fit
    else
        verify "$src"
        for study in hub cycle; do
            mkdir "$run/$study"
            cp "$src/$study/"*.tsv "$run/$study/"
        done
    fi
    "$py" -B "$t/u29_hub.py" "$run/hub" "$data" "$run/transfer"
    "$py" -B "$t/u29_cycle.py" "$run/cycle" "$data" "$run"
    "$py" -B "$t/u29_pilot.py" "$run/pilot" "$data"
    "$py" -B "$t/u29_replay.py" "$run/pilot" "$data" "$run/pilot"
    "$py" -B "$t/u29_guard.py" "$run/guard" "$data" "$run/pilot"
    "$py" -B "$t/u29_report.py" "$run" "$run"
    verify "$run"
fi
cmp "$run/registered.txt" "$t/u29_protocol.txt"
"$py" -B "$t/u29_report.py" "$run" "$work"
"$py" -B "$t/u29_literal.py"
"$py" -B "$t/u29_check.py" "$run" "$data"
for file in "$work"/u29-*.tsv; do cmp "$file" "$run/${file##*/}"; done
for file in "$tables"/u29-*.tsv; do
    find "$run" -maxdepth 2 -name "${file##*/}" -print >"$work/matches"
    [[ $(wc -l <"$work/matches") == 1 ]]
    cmp "$file" "$(cat "$work/matches")"
done
echo "U29 $mode passed"
