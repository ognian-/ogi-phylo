#!/usr/bin/env bash
# A30 d10 ledger, integer replay or fresh measurements with frozen proposals.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
mode=build
case ${1:-} in
    --check|--ledger) mode=${1#--}; shift ;;
esac
if (( $# != 2 )); then
    echo "usage: $0 [--check|--ledger] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A30-B30
data=$(realpath -e -- "$2")
src=$data/larch3-A30-B30.H0IyfLus/proof
if [[ $mode == build ]]; then mkdir -p -- "$1"; fi
out=$(realpath -e -- "$1")
py=${PYTHON:-python3}
solve=${A30_FIT_PYTHON:-$py}
function verify_archived_d10_prices() {
    (cd -- "$src" && sha256sum --quiet -c "$tables/d10-proof.sha256")
}
if [[ $out == "$src" && $mode != build ]]; then
    verify_archived_d10_prices
    for name in actions branches children groups licences match pieces priorities stages; do
        cmp -- "$out/d10-$name.tsv" "$tables/d10-$name.tsv"
    done
fi
flags=()
if [[ $mode == build ]]; then
    if [[ -e "$out/prices.tsv" ]]; then
        echo 'Use a fresh output directory or --check for an existing run.' >&2
        exit 2
    fi
    leaf=()
    if [[ ${A30_REFIT:-0} == 1 ]]; then
        "$solve" -B "$here/a30_price.py" "$out" "$data"
        leaf=(--fit)
    else
        verify_archived_d10_prices
        for prefix in '' leaf- branch-; do
            cp -- "$src/$prefix"{prices,fit-times}.tsv "$out/"
        done
        "$py" -B "$here/a30_price.py" "$out" "$data" --check
        solve=$py
    fi
    "$py" -B "$here/a30_measure.py" "$out" "$data"
    for stage in leaves branch; do
        "$solve" -B "$here/a30_$stage.py" "$out" "$data" "${leaf[@]}"
    done
    "$py" -B "$here/a30_finish.py" "$out"
else
    flags=(--check)
    if [[ $mode == check ]]; then
        for stage in price measure leaves branch; do
            "$py" -B "$here/a30_$stage.py" "$out" "$data" --check
        done
        "$py" -B "$here/a30_finish.py" "$out" --check
    fi
fi
"$py" -B "$here/a30_report.py" "$out" "$data" "${flags[@]}"
"$py" -B "$here/a30_audit.py" "$out" "$data"
"$py" -B "$here/a30_literal.py"
