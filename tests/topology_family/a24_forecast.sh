#!/usr/bin/env bash
# Replay archived proposals with independent exact decisions or acquire new ones.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=0
if [[ ${1:-} == --check ]]; then check=1; shift; fi
if (( $# < 1 || $# > 2 )); then
    echo "usage: $0 [--check] FORECAST_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
out=$(realpath -m -- "$1")
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
archive=$data/larch3-A24-B24.zSsgzIxi/forecast
prior=$data/larch3-A23-B23.7YViPMG3
pins=$here/../../publication/A24-B24/d10-forecast
(cd -- "$prior/proof" && sha256sum --quiet -c "$pins-inputs.sha256")
(cd -- "$prior/forecast" && sha256sum --quiet -c "$pins-prior.sha256")
(cd -- "$here/../.." && sha256sum --quiet -c "$pins-protocol.sha256")
python3 -B "$here/a24_forecast_checks.py"
verify_ledger() {
    (cd -- "$out" && sha256sum --quiet -c "$pins-results.sha256")
    python3 -B "$here/a24_forecast_checks.py" "$out"
    for tag in comparison disagreements exclusions lp transfer debits extended substitution substitution-work gates example; do
        cmp -- "$out/d10-forecast-$tag.tsv" "$pins-$tag.tsv"
    done
    if [[ ${A24_REFIT:-0} != 1 ]]; then
        (cd -- "$out" && sha256sum --quiet -c "$pins-timing.sha256")
        cmp -- "$out/d10-forecast-timing.tsv" "$pins-timing.tsv"
    fi
}
if (( check )); then
    verify_ledger
    exit 0
fi
mkdir -p -- "$out"
[[ ! -e $out/excluded.tsv && $out != "$archive" ]]
worker() {
    local lo=$1 bank=$2 hi=$3 fit=() python=python3
    if [[ ${A24_REFIT:-0} == 1 ]]; then
        fit=(--fit)
        python=${A24_FIT_PYTHON:-python3}
    else
        local name
        for name in lp-$lo-prices lp-$lo-log steps-$lo cpu-$lo extended-$lo-steps bank-$bank-prices; do
            [[ ! -e $out/$name.tsv ]]
            cp -- "$archive/$name.tsv" "$out/"
        done
    fi
    "$python" -B "$here/a24_forecast_lp.py" "$out" "$lo" "$((lo+47))" --data "$data" "${fit[@]}"
    "$python" -B "$here/a24_forecast_search.py" "$out" "$lo" --data "$data" "${fit[@]}"
    "$python" -B "$here/a24_forecast_bank.py" "$out" "$bank" "$hi" --data "$data" "${fit[@]}"
}
case ${A24_WORKERS:-1} in
    1) worker 49 1 384; worker 1 1437 1628 ;;
    2) worker 49 1 384 & pid=$!
       worker 1 1437 1628
       wait "$pid" ;;
    *) echo "Use one or two workers" >&2; exit 2 ;;
esac
transfer_worker() {
    local lo=$1 fit=() python=python3
    if [[ ${A24_REFIT:-0} == 1 ]]; then
        fit=(--fit)
        python=${A24_FIT_PYTHON:-python3}
    else
        [[ ! -e $out/transfer-$lo-steps.tsv ]]
        cp -- "$archive/transfer-$lo-steps.tsv" "$out/"
    fi
    "$python" -B "$here/a24_forecast_transfer.py" "$out" "$lo" --data "$data" "${fit[@]}"
}
if [[ ${A24_WORKERS:-1} == 2 ]]; then
    transfer_worker 1 & pid=$!
    transfer_worker 49
    wait "$pid"
else
    transfer_worker 1
    transfer_worker 49
fi
python3 -B "$here/a24_forecast_report.py" "$out" --data "$data"
verify_ledger
