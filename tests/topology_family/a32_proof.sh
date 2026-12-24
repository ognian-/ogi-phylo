#!/usr/bin/env bash
# A32 d10 integer covers, charged projections, signed groups and remaining boxes.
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
tables=$here/../../publication/A32-B32
data=$(realpath -e -- "$2")
src=$data/larch3-A32-B32.KvjqtxmH/proof
if [[ $mode == measure ]]; then mkdir -p -- "$1"; fi
out=$(realpath -e -- "$1")
py=${PYTHON:-python3}
solve=$py
function verify_a32_d10() {
    (cd -- "$src" && sha256sum --quiet -c "$tables/d10-proof.sha256")
    for path in "$src"/d10-*.tsv; do
        cmp -- "$path" "$tables/${path##*/}"
    done
}
if [[ $mode == measure ]]; then
    if [[ -e "$out/main" || -e "$out/queue-prices.tsv" || -e "$out/limits.tsv" ]]; then
        echo 'Use a fresh output directory or --check for an existing run.' >&2
        exit 2
    fi
    if [[ ${A32_REFIT:-0} == 1 ]]; then
        mode=fit
        solve=${A32_FIT_PYTHON:-$py}
    else
        verify_a32_d10
        for name in main next more carry; do
            mkdir -- "$out/$name"
            cp -- "$src/$name/"*.tsv "$out/$name/"
        done
        cp -- "$src/"{d10-transfer,d10-lifts,queue-prices,queue-fit-times,live-prices,live-fit-times,box-prices,box-times}.tsv "$out/"
    fi
elif [[ $src == "$out" ]]; then
    verify_a32_d10
fi
"$solve" -B "$here/a32_proof.py" "$out" "$data" "$mode"
"$py" -B "$here/a32_literal.py"
