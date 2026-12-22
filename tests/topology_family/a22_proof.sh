#!/usr/bin/env bash
# The wave is gated by a sealed ranking. Intersect only replayed, disjoint partitions.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 parents|wave|orders|combine PROOF_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A22-B22
root=$(realpath -e -- "${3:-$here/../../../ogi-phylo-results}")
prior=$root/larch3-A22-B22.UlN4aieW/proof
if [[ $1 == parents ]]; then mkdir -- "$2"; fi
work=$(realpath -e -- "$2")
refit=${A22_REFIT:-0}
fit=${A22_FIT_PYTHON:-python3}
replay_a22() {
    local driver=$here/a22_$1.py
    shift
    if [[ $refit == 1 ]]; then
        "$fit" -B "$driver" "$work" --data "$root" --fit "$@"
    fi
    python3 -B "$driver" "$work" --data "$root" "$@"
}
case "$1" in
    parents)
        if [[ $refit != 1 ]]; then cp -- "$prior/parents.tsv" "$work/"; fi
        replay_a22 inputs
        ;;
    wave)
        if [[ $refit != 1 ]]; then cp -- "$prior"/{trials,leaves}-12.tsv "$work/"; fi
        replay_a22 wave
        ;;
    orders)
        python3 -B "$here/a22_guards.py"
        "${PYTHON:-python3}" -B "$here/a22_rank.py" "$work" --data "$root"
        if [[ $refit != 1 ]]; then
            cp -- "$prior"/{trials,leaves}-outer.tsv "$work/"
            cp -- "$prior"/trials-{follow,marginal,direct,modes,shuffle}.tsv "$work/"
        fi
        replay_a22 outer
        for arm in follow marginal direct modes shuffle; do
            replay_a22 search "$arm"
        done
        python3 -B "$here/a22_join.py" "$work" --data "$root" --workers "${A22_WORKERS:-1}"
        python3 -B "$here/a22_signed.py" "$work" --data "$root"
        python3 -B "$here/a22_signed.py" "$work" --data "$root" --verify
        ;;
    combine)
        bash "$here/a22_forecast.sh" --check "$work/../forecast" "$root"
        python3 -B "$here/a22_join.py" "$work" --data "$root" --assemble
        python3 -B "$here/a22_conjunction.py" "$work" --data "$root"
        (cd -- "$work" && sha256sum --quiet -c "$tables/d10-proof.sha256")
        ;;
    *) exit 2 ;;
esac
