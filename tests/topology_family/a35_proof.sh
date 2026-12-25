#!/usr/bin/env bash
# A35 d10 charged projections, signed covers and physical steering.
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
tables=$here/../../publication/A35-B35
data=$(realpath -e -- "$2")
src=$data/larch3-A35-B35.uaa3dHT0/proof
if [[ $mode == measure ]]; then mkdir -p -- "$1"; fi
out=$(realpath -e -- "$1")
py=${PYTHON:-python3}
solve=$py
function verify_a35_d10() {
    (cd -- "$src" && sha256sum --quiet -c "$tables/d10-proof.sha256")
    for path in "$src"/d10-*.tsv; do
        cmp -- "$path" "$tables/${path##*/}"
    done
}
if [[ $mode == measure ]]; then
    if [[ -e "$out/seed-prices.tsv" || -e "$out/live-prices.tsv" || -e "$out/limits.tsv" ]]; then
        echo 'Use a fresh output directory or --check for an existing run.' >&2
        exit 2
    fi
    if [[ ${A35_REFIT:-0} == 1 ]]; then
        mode=fit
        solve=${A35_FIT_PYTHON:-$py}
    else
        verify_a35_d10
        cp -- "$src/"{seed-*,live-prices,live-fit-times,prices,points,times}.tsv "$out/"
        cp -- "$src/"{visits,support,quartets,cases,offers,bank,probes,joined,work,grown,displays}.tsv "$out/"
        cp -- "$src/"{start-cells,start-times,finish-cells,finish-times,inner-prices,inner-times}.tsv "$out/"
        cp -- "$src/"{d10-starts,d10-inner,d10-payments,d10-colours,d10-colour-rows,colour-times}.tsv "$out/"
    fi
elif [[ $src == "$out" ]]; then
    verify_a35_d10
fi
"$solve" -B "$here/a35_proof.py" "$out" "$data" "$mode"
"$py" -B "$here/a35_literal.py"
