#!/usr/bin/env bash
# Run stages in the order shown in publication/benchmark-a23-b23.sh.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 parents|wave|outer|orders|priority|combine PROOF_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A23-B23
root=$(realpath -e -- "${3:-$here/../../../ogi-phylo-results}")
prior=$root/larch3-A23-B23.7YViPMG3/proof
if [[ $1 == parents ]]; then mkdir -- "$2"; fi
work=$(realpath -e -- "$2")
refit=${A23_REFIT:-0}
fit=${A23_FIT_PYTHON:-python3}
if [[ ${A23_ENGINE:-native} == native && $1 != parents && $1 != wave ]]; then
    "${CXX:-c++}" -std=c++20 -Wall -Wextra -O3 -shared -fPIC "$here/a23_bans.cpp" \
        -o "$work/bans.so" -lgmpxx -lgmp
    export A23_BANS=$work/bans.so
else
    unset A23_BANS
fi
replay_a23() {
    local driver=$here/a23_$1.py
    shift
    if [[ $refit == 1 ]]; then
        "$fit" -B "$driver" "$work" --data "$root" --fit "$@"
    fi
    python3 -B "$driver" "$work" --data "$root" "$@"
}
prepare_a23() {
    if [[ $refit != 1 ]]; then
        local file
        for file in "$@"; do cp -- "$prior/$file.tsv" "$work/"; done
    fi
}
case "$1" in
    parents)
        prepare_a23 parents parent-strict
        replay_a23 inputs
        ;;
    wave)
        prepare_a23 trials-14 leaves-14
        replay_a23 wave
        ;;
    outer)
        python3 -B "$here/a23_bans.py"
        python3 -B "$here/a23_overlay.py" "$work" --data "$root"
        for n in 0 1 2; do
            prepare_a23 "trials-outer$n" "leaves-outer$n"
            replay_a23 outer "$n"
        done
        for n in 0 1 2; do
            prepare_a23 "trials-more$n"
            replay_a23 extend "$n"
        done
        ;;
    orders)
        python3 -B "$here/a23_guards.py"
        python3 -B "$here/a23_rank.py" "$work" --data "$root" --prepare
        python3 -B "$here/a23_rank.py" "$work" --data "$root"
        for arm in marginal conditional reverse shuffle; do
            prepare_a23 "trials-$arm"
            replay_a23 orders "$arm"
        done
        python3 -B "$here/a23_signed.py" "$work" --data "$root"
        python3 -B "$here/a23_contrasts.py" "$work"
        python3 -B "$here/a23_filter.py" "$work" --data "$root"
        ;;
    priority)
        python3 -B "$here/a23_priority.py" "$work" --data "$root"
        for n in 0 1 2; do
            prepare_a23 "trials-priority$n"
            replay_a23 priority "$n"
        done
        ;;
    combine)
        bash "$here/a23_forecast.sh" --check "$work/../forecast" "$root"
        python3 -B "$here/a23_assemble.py" "$work" --data "$root"
        (cd -- "$work" && sha256sum --quiet -c "$tables/d10-proof.sha256")
        ;;
    *) exit 2 ;;
esac
