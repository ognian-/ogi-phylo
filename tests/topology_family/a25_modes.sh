#!/usr/bin/env bash
# Offline A25. Check all stages in sequence. Refitting needs SciPy.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
here=$(cd "$(dirname "$0")" && pwd)
data=$(realpath "${2:?STAGE RESULTS_ROOT DEST}")
out=$(realpath -m "${3:?output directory}")
archive=$data/larch3-A25-B25.utnRMJaI/modes
pub=$here/../../publication/A25-B25
py=${PYTHON:-python3}
opts=()
if [[ ${A25_REFIT:-0} == 1 ]]; then opts+=(--fit); fi
mkdir -p "$out"
copy_inputs() {
    if [[ ${#opts[@]} == 0 && $out != "$archive" ]]; then
        local item
        for item in "$@"; do cp "$archive/$item" "$out/$item"; done
    fi
}
pins() {
        (cd "$out" && sha256sum seal.sha256 base-excluded.tsv prices.tsv effects.tsv lift-excluded.tsv \
            chain.tsv chain-prices.tsv chain-results.tsv chain-excluded.tsv ablation-prices.tsv \
            excluded.tsv d10-modes-{work,faces,outcomes,chain,closures,ablation}.tsv >report.sha256)
}
case "$1" in
    replay)
        [[ ${#opts[@]} == 0 ]] || exit 2
        copy_inputs base.tsv menu.tsv orders.tsv seal.sha256 prices.tsv chain.tsv chain-prices.tsv ablation-prices.tsv
        cmp "$out/seal.sha256" "$pub/d10-modes-seal.sha256"
        "$py" -B "$here/a25_modes_replay.py" "$out" "$data"
        pins
        cmp "$out/report.sha256" "$pub/d10-modes-report.sha256"
        ;;
    pins)
        pins
        ;;
    controls)
        "$py" -B "$here/a25_lift_check.py"
        ;;
    base)
        copy_inputs base.tsv
        "$py" -B "$here/a25_modes_base.py" "$out" "$data" "${opts[@]}"
        ;;
    seal)
        if [[ ${A25_RERANK:-0} == 1 || ${#opts[@]} != 0 ]]; then
            "$py" -B "$here/a25_modes.py" "$out" "$data"
        else
            copy_inputs orders.tsv menu.tsv seal.sha256
        fi
        cmp "$out/seal.sha256" "$pub/d10-modes-seal.sha256"
        ;;
    prices)
        copy_inputs prices.tsv
        "$py" -B "$here/a25_modes_prices.py" "$out" "$data" "${opts[@]}"
        ;;
    chain)
        copy_inputs chain.tsv chain-prices.tsv
        "$py" -B "$here/a25_lift_chain.py" "$out" "$data" "${opts[@]}"
        ;;
    ablate)
        copy_inputs ablation-prices.tsv
        "$py" -B "$here/a25_lift_ablate.py" "$out" "$data" "${opts[@]}"
        ;;
    report)
        "$py" -B "$here/a25_modes_report.py" "$out" "$data"
        pins
        ;;
    *) exit 2 ;;
esac
