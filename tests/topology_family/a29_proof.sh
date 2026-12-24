#!/usr/bin/env bash
# Fit or replay the d10 licensed prices, signed tails and one cap per parent.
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
tables=$here/../../publication/A29-B29
data=$(realpath -e -- "$2")
src=$data/larch3-A29-B29.mhdFDpuN/proof
if [[ $mode == build ]]; then mkdir -p -- "$1/extension"; fi
out=$(realpath -e -- "$1")
py=${PYTHON:-python3}
solve=${A29_FIT_PYTHON:-$py}
function verify_archived_d10_prices() {
    (cd -- "$src" && sha256sum --quiet -c "$tables/d10-proof.sha256")
    (cd -- "$src/extension" && sha256sum --quiet -c "$tables/d10-extension.sha256")
}
if [[ $out == "$src" && $mode != build ]]; then
    verify_archived_d10_prices
    for name in actions children groups licences match priorities stages; do
        cmp -- "$out/d10-$name.tsv" "$tables/d10-$name.tsv"
        cmp -- "$out/extension/d10-$name.tsv" "$tables/d10-extension-$name.tsv"
    done
fi
if [[ $mode == build ]]; then
    if [[ -e "$out/third.tsv" || -e "$out/extension/third.tsv" ]]; then
        echo 'Found an existing run. Use --check to verify it or build into a fresh output directory.' >&2
        exit 2
    fi
    if [[ ${A29_REFIT:-0} != 1 ]]; then verify_archived_d10_prices; fi
fi
for study in primary extension; do
    run=$out
    frozen=$src
    flags=()
    if [[ $study == extension ]]; then
        run=$out/extension
        frozen=$src/extension
        flags=(--extension)
    fi
    if [[ $mode == build ]]; then
        if [[ ${A29_REFIT:-0} == 1 ]]; then
            "$solve" -B "$here/a29_price.py" "$run" "$data" "${flags[@]}"
            "$solve" -B "$here/a29_groups.py" "$run" "$data" "${flags[@]}"
            if [[ $study == primary ]]; then
                "$solve" -B "$here/a29_leaves.py" "$run" "$data" --fit
            fi
        else
            cp -- "$frozen"/{third,groups,group-prices}.tsv "$run/"
            "$py" -B "$here/a29_price.py" "$run" "$data" --check "${flags[@]}"
            "$py" -B "$here/a29_groups.py" "$run" "$data" --check "${flags[@]}"
            if [[ $study == primary ]]; then
                cp -- "$frozen/leaf-prices.tsv" "$run/"
                "$py" -B "$here/a29_leaves.py" "$run" "$data"
            fi
        fi
        for stage in measure local; do
            "$py" -B "$here/a29_$stage.py" "$run" "$data" "${flags[@]}"
        done
        if [[ $study == extension ]]; then
            "$py" -B "$here/a29_fallback.py" "$run" "$data"
        fi
        "$py" -B "$here/a29_report.py" "$run" "$data" "${flags[@]}"
    else
        if [[ $mode == check ]]; then
            for stage in price measure groups local; do
                "$py" -B "$here/a29_$stage.py" "$run" "$data" --check "${flags[@]}"
            done
            if [[ $study == primary ]]; then
                "$py" -B "$here/a29_leaves.py" "$run" "$data" --check
            else
                "$py" -B "$here/a29_fallback.py" "$run" "$data" --check
            fi
        fi
        "$py" -B "$here/a29_report.py" "$run" "$data" --check "${flags[@]}"
    fi
    "$py" -B "$here/a29_audit.py" "$run" "$data" "${flags[@]}"
done
"$py" -B "$here/a29_literal.py"
