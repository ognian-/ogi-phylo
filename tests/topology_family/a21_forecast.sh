#!/usr/bin/env bash
# First grade sealed offers. Only --after consumes the separate unsealed diagnostic.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
audit=0
extra=0
while (( $# )); do
    case $1 in
        --check) audit=1; shift ;;
        --after) extra=1; shift ;;
        *) break ;;
    esac
done
if (( $# < 1 || $# > 2 )); then
    echo "usage: $0 [--check] [--after] FORECAST_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
out=$(realpath -m -- "$1")
base=$(dirname -- "$out")
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
archive=$data/larch3-A21-B21.zMYXFzug/forecast
pins=$here/../../publication/A21-B21/d10-forecast
(cd -- "$base" && sha256sum --quiet -c "$pins-inputs.sha256")
if (( ! audit && ! extra )); then
    mkdir -- "$out"
    if [[ ${A21_REFIT:-0} == 1 ]]; then
        "${A21_FIT_PYTHON:-python3}" -B "$here/a21_forecast.py" "$out" --data "$data" --fit
    else
        cp -- "$archive/"{control,menu}-prices.tsv "$out/"
    fi
    python3 -B "$here/a21_forecast.py" "$out" --data "$data"
    python3 -B "$here/a21_forecast_report.py" "$out"
fi
(cd -- "$out" && sha256sum --quiet -c "$pins.sha256")
if (( extra )); then
    (cd -- "$base" && sha256sum --quiet -c "$pins-adaptive-input.sha256")
    if (( ! audit )); then
        if [[ ${A21_REFIT:-0} == 1 ]]; then
            "${A21_FIT_PYTHON:-python3}" -B "$here/a21_forecast_after.py" "$out" --data "$data" --fit
        else
            cp -- "$archive/after-prices.tsv" "$out/"
        fi
        python3 -B "$here/a21_forecast_after.py" "$out" --data "$data"
    fi
    (cd -- "$out" && sha256sum --quiet -c "$pins-adaptive.sha256")
    old=$data/larch3-A19-B19.eMcgLgLA/repacking/catalog.tsv
    [[ $(sha256sum -- "$old" | cut -d' ' -f1) == b39befec1a22a6eb51c576289c6a7bf9b13544fe94794331bb8f6dd86ed3203d ]]
    python3 -B "$here/a21_forecast_complements.py" "$out" "$old" | cmp "$pins-complements.tsv" -
fi
