#!/usr/bin/env bash
# Offline d10 wave 19 trial. Use a fresh output directory for each replay.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
here=$(cd "$(dirname "$0")" && pwd)
py=${PYTHON:-python3}
if [[ ${1:-} == controls ]]; then
    exec "$py" -B "$here/a27_cover_check.py"
fi
data=$(realpath "${2:?STAGE RESULTS_ROOT DEST}")
out=$(realpath -m "${3:?output directory}")
archive=$data/larch3-A27-B27.vrbzyRru/modes
pub=$here/../../publication/A27-B27
mkdir -p "$out"
pins() {
    (cd "$out" && sha256sum seal.sha256 prices.tsv trajectory.tsv forecast.tsv \
        chain.tsv chain-prices.tsv chain-work.tsv chain-results.tsv prior.tsv \
        {seed,small,deep}-{prices,results}.tsv {base,lift,chain,reserve}-excluded.tsv excluded.tsv \
        d10-modes-{forecast,schedules,chain,branches,integer,closures,boxes}.tsv >report.sha256)
}
case "$1" in
    holdout)
        "$py" -B "$here/a27_modes_holdout.py" "$archive" "$data" "$out"
        (cd "$out" && sha256sum --check "$pub/d10-modes-holdout.sha256")
        ;;
    replay|regenerate|refit)
        [[ "$out" != "$archive" ]] || { echo "Use a fresh scratch directory" >&2; exit 1; }
        cp "$pub/d10-modes-protocol.txt" "$out/protocol.txt"
        opts=()
        if [[ $1 == refit ]]; then
            opts+=(--fit)
        else
            cp "$archive"/{base,prices,chain,chain-prices,chain-work,seed-prices,small-prices,deep-prices}.tsv "$out/"
            if [[ $1 == regenerate ]]; then
                opts+=(--regenerate)
            else
                cp "$archive"/{menu.tsv,discovery.tsv,seal.sha256} "$out/"
            fi
        fi
        "$py" -B "$here/a27_modes_replay.py" "$out" "$data" "${opts[@]}"
        pins
        cmp "$out/report.sha256" "$pub/d10-modes-report.sha256"
        for file in "$out"/d10-modes-*.tsv; do
            cmp "$file" "$pub/$(basename "$file")"
        done
        ;;
    pins) pins ;;
    *) exit 2 ;;
esac
