#!/usr/bin/env bash
# Offline signed d10 experiments. Use a fresh output directory.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
here=$(cd "$(dirname "$0")" && pwd)
data=$(realpath "${2:?STAGE RESULTS_ROOT DEST}")
out=$(realpath -m "${3:?output directory}")
archive=$data/larch3-A26-B26.aSa3Lwr5/modes
pub=$here/../../publication/A26-B26
py=${PYTHON:-python3}
mkdir -p "$out"
pins() {
    (cd "$out" && sha256sum seal.sha256 prices.tsv nominations.tsv trajectory.tsv forecast.tsv work.tsv \
        chain.tsv chain-prices.tsv chain-work.tsv chain-results.tsv cover-prices.tsv extra-prices.tsv \
        reserve-prices.tsv reserve-results.tsv {base,lift,chain,reserve}-excluded.tsv excluded.tsv \
        d10-modes-{minimum,extra,donors,outcomes,forecast,arrivals,depth,reserve,closures,work}.tsv >report.sha256)
}
case "$1" in
    replay|regenerate|refit)
        [[ "$out" != "$archive" ]] || { echo "Use a fresh scratch directory" >&2; exit 1; }
        cp "$pub/d10-modes-protocol.txt" "$out/protocol.txt"
        opts=()
        if [[ $1 == refit ]]; then
            opts+=(--fit)
        else
            cp "$archive"/{base,prices,chain,chain-prices,chain-work,cover-prices,extra-prices,reserve-prices}.tsv "$out/"
            if [[ $1 == regenerate ]]; then
                opts+=(--regenerate)
            else
                cp "$archive"/{menu.tsv,discovery.tsv,seal.sha256} "$out/"
            fi
        fi
        "$py" -B "$here/a26_modes_replay.py" "$out" "$data" "${opts[@]}"
        pins
        cmp "$out/report.sha256" "$pub/d10-modes-report.sha256"
        ;;
    dormant)
        "$py" -B "$here/a26_modes_dormant.py" "$archive" "$data" "$out"
        (cd "$out" && sha256sum -c "$pub/d10-modes-dormant.sha256")
        ;;
    controls) "$py" -B "$here/a26_cover_check.py" ;;
    pins) pins ;;
    *) exit 2 ;;
esac
