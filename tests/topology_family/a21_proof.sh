#!/usr/bin/env bash
# The lock on the unsplit parents must precede wave ten. Grade before assembling.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 parents|wave|prices PROOF_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A21-B21
root=$(realpath -e -- "${3:-$here/../../../ogi-phylo-results}")
prior=$root/larch3-A21-B21.zMYXFzug/proof
if [[ $1 == parents ]]; then mkdir -- "$2"; fi
work=$(realpath -e -- "$2")
refit=${A21_REFIT:-0}
fit=${A21_FIT_PYTHON:-python3}
replay_a21() {
    local driver=$here/a21_$1.py
    shift
    if [[ $refit == 1 ]]; then
        "$fit" -B "$driver" "$work" --data "$root" --fit "$@"
    fi
    python3 -B "$driver" "$work" --data "$root" "$@"
}
case "$1" in
    parents)
        if [[ $refit != 1 ]]; then cp -- "$prior/parents.tsv" "$work/"; fi
        replay_a21 inputs
        ;;
    wave)
        if [[ $refit != 1 ]]; then cp -- "$prior"/{trials,leaves}-10.tsv "$work/"; fi
        replay_a21 wave
        ;;
    prices)
        python3 -B "$here/a21_guards.py"
        bash "$here/a21_forecast.sh" --check --after "$work/../forecast" "$root"
        if [[ $refit != 1 ]]; then
            cp -- "$prior"/{offers,stages,leaf-points,integer{,-base,-pairs}-prices}.tsv "$work/"
            cp -- "$prior"/{trials,leaves}-{direct,reuse}.tsv "$work/"
        fi
        replay_a21 reprice
        replay_a21 integral --control
        replay_a21 integral --pairs
        replay_a21 integral
        replay_a21 leaf
        replay_a21 continue direct
        replay_a21 continue reuse
        python3 -B "$here/a21_assemble.py" "$work" --data "$root"
        (cd -- "$work" && sha256sum --quiet -c "$tables/d10-proof.sha256")
        ;;
    *) exit 2 ;;
esac
