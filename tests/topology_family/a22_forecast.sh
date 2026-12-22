#!/usr/bin/env bash
# Replay A22 control between modes seal and grade, then price all menus.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 control|prices|bank|--check|--check-bank FORECAST_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
stage=$1
case "$stage" in control|prices|bank|--check|--check-bank) ;; *) exit 2 ;; esac
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
out=$(realpath -m -- "$2")
base=$(dirname -- "$out")
data=$(realpath -e -- "${3:-$here/../../../ogi-phylo-results}")
archive=$data/larch3-A22-B22.UlN4aieW/forecast
pins=$here/../../publication/A22-B22/d10-forecast
run_stage() {
    local cmd=$1 src=$2
    local args=("$here/a22_forecast.py" "$cmd" "$out" --data "$data" --workers "${A22_WORKERS:-2}")
    if [[ ${A22_REFIT:-0} == 1 ]]; then
        "${A22_FIT_PYTHON:-python3}" -B "${args[@]}" --fit
    else
        cp -- "$archive/$src-prices.tsv" "$out/"
        python3 -B "${args[@]}"
    fi
}
(cd -- "$base" && sha256sum --quiet -c "$pins-inputs.sha256")
if [[ $stage == control ]]; then
    mkdir -- "$out"
    run_stage pre parent-pairs
    run_stage control control
fi
(cd -- "$out" && sha256sum --quiet -c "$pins-control.sha256")
if [[ $stage != control ]]; then
    (cd -- "$base" && sha256sum --quiet -c "$pins-refresh.sha256")
    if [[ $stage == prices ]]; then
        [[ ! -e $out/menu-prices.tsv ]]
        run_stage prices menu
        python3 -B "$here/a22_forecast_report.py" "$out"
    fi
    (cd -- "$out" && sha256sum --quiet -c "$pins-prices.sha256")
    for result in "$out"/d10-forecast-{grades,comparison,retained,sparse,work}.tsv; do
        cmp -- "$result" "$here/../../publication/A22-B22/${result##*/}"
    done
fi
if [[ $stage == bank ]]; then
    [[ ! -e $out/bank-prices.tsv ]]
    if [[ ${A22_REFIT:-0} == 1 ]]; then
        "${A22_FIT_PYTHON:-python3}" -B "$here/a22_forecast_bank.py" "$out" --data "$data" --fit
    else
        cp -- "$archive/bank-prices.tsv" "$out/"
        python3 -B "$here/a22_forecast_bank.py" "$out" --data "$data"
    fi
fi
if [[ $stage == bank || $stage == --check-bank ]]; then
    (cd -- "$out" && sha256sum --quiet -c "$pins-bank.sha256")
    cmp -- "$out/d10-forecast-bank.tsv" "$pins-bank.tsv"
fi
