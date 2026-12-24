#!/usr/bin/env bash
# A33 d10 projection pricing, integer returns and signed intersection flow.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE
mode=measure
case ${1:-} in
    --check|--ledger) mode=${1#--}; shift ;;
esac
if (( $# != 2 )); then
    echo "usage: $0 [--check|--ledger] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A33-B33
data=$(realpath -e -- "$2")
src=$data/larch3-A33-B33.E0k2xWC6/proof
if [[ $mode == measure ]]; then mkdir -p -- "$1"; fi
out=$(realpath -e -- "$1")
py=${PYTHON:-python3}
solve=$py
function verify_a33_d10() {
    (cd -- "$src" && sha256sum --quiet -c "$tables/d10-proof.sha256")
    for path in "$src"/d10-*.tsv; do
        cmp -- "$path" "$tables/${path##*/}"
    done
}
if [[ $mode == measure ]]; then
    if [[ -e "$out/main" || -e "$out/common-prices.tsv" || -e "$out/limits.tsv" ]]; then
        echo 'Use a fresh output directory or --check for an existing run.' >&2
        exit 2
    fi
    if [[ ${A33_REFIT:-0} == 1 ]]; then
        mode=fit
        solve=${A33_FIT_PYTHON:-$py}
    else
        verify_a33_d10
        for stage in main next; do
            mkdir -- "$out/$stage"
            cp -- "$src/$stage/"*.tsv "$out/$stage/"
        done
        cp -- "$src/"{common-prices,common-fit-times,live-prices,live-fit-times,box-prices,box-times,focused-prices,focused-times,inner-prices,inner-times,d10-inner}.tsv "$out/"
    fi
elif [[ $src == "$out" ]]; then
    verify_a33_d10
fi
"$solve" -B "$here/a33_proof.py" "$out" "$data" "$mode"
"$py" -B "$here/a33_literal.py"
