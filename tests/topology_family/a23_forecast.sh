#!/usr/bin/env bash
# Run pre before sealing, then control and prices after wave 14.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 pre|control|prices|extra|reserve|--check-prices|--check FORECAST_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
stage=$1
case "$stage" in pre|control|prices|extra|reserve|--check-prices|--check) ;; *) exit 2 ;; esac
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
out=$(realpath -m -- "$2")
base=$(dirname -- "$out")
data=$(realpath -e -- "${3:-$here/../../../ogi-phylo-results}")
archive=$data/larch3-A23-B23.7YViPMG3/forecast
pins=$here/../../publication/A23-B23/d10-forecast
run_python() {
    if [[ ${A23_REFIT:-0} == 1 ]]; then
        "${A23_FIT_PYTHON:-python3}" -B "$@" --data "$data" --fit
    else
        python3 -B "$@" --data "$data"
    fi
}
copy_inputs() {
    local tag
    for tag in "$@"; do
        [[ ! -e $out/$tag.tsv ]]
        if [[ ${A23_REFIT:-0} != 1 ]]; then cp -- "$archive/$tag.tsv" "$out/"; fi
    done
}
check_output() {
    local tag
    (cd -- "$out" && sha256sum --quiet -c "$pins-$1.sha256")
    shift
    for tag in "$@"; do cmp -- "$out/d10-forecast-$tag.tsv" "$pins-$tag.tsv"; done
}
report_stage() {
    python3 -B "$here/a23_forecast_report.py" "$stage" "$out" "$data"
}
if [[ $stage == pre ]]; then
    mkdir -- "$out"
    copy_inputs parent-pairs-prices
    run_python "$here/a23_forecast.py" pre "$out" --workers "${A23_WORKERS:-2}"
fi
check_output pre
if [[ $stage == pre ]]; then exit 0; fi
(cd -- "$base" && sha256sum --quiet -c "$pins-inputs.sha256")
if [[ $stage == control ]]; then
    copy_inputs control-prices first-prices siblings-prices siblings-first-prices
    run_python "$here/a23_forecast.py" control "$out" --workers "${A23_WORKERS:-2}"
fi
check_output control
if [[ $stage == control ]]; then exit 0; fi
if [[ $stage == prices ]]; then
    copy_inputs menu-prices siblings-menu-prices
    run_python "$here/a23_forecast.py" prices "$out" --workers "${A23_WORKERS:-2}"
    report_stage
fi
check_output prices grades comparison work
if [[ $stage == prices || $stage == --check-prices ]]; then exit 0; fi
if [[ $stage == extra ]]; then
    for lo in 97 385; do
        if [[ $lo == 97 ]]; then hi=384; else hi=600; fi
        copy_inputs "extra-$lo-prices" "extra-$lo-log"
        run_python "$here/a23_forecast_outer.py" "$out" "$lo" "$hi"
    done
    report_stage
fi
check_output extra extra
if [[ $stage == extra ]]; then exit 0; fi
python3 -B "$here/a23_forecast_checks.py"
if [[ $stage == reserve ]]; then
    copy_inputs unsplit-prices integer-primary-steps integer-97-steps integer-385-steps
    for part in primary 97 385; do
        run_python "$here/a23_forecast_reserve.py" "$out" "$part"
    done
    report_stage
fi
check_output reserve reserve
if [[ $stage == reserve ]]; then
    copy_inputs plain-steps
    run_python "$here/a23_forecast_compare.py" "$out"
fi
check_output compare plain example
python3 -B "$here/a23_forecast_checks.py" "$out"
