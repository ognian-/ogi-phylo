#!/usr/bin/env bash
# Refit, reuse frozen exact multipliers or replay the d10 parent bounds.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
mode=build
if [[ ${1:-} == --check ]]; then mode=check; shift; fi
if (( $# != 2 )); then
    echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
data=$(realpath -e -- "$2")
src=$data/larch3-A28-B28.6yV6R34x/proof
tables=$here/../../publication/A28-B28
workers=${A28_WORKERS:-3}
if [[ $mode == build ]]; then mkdir -p -- "$1"; fi
out=$(realpath -e -- "$1")
if [[ $mode == check ]]; then
    if [[ $out == "$src" ]]; then
        (cd "$out" && sha256sum --quiet -c "$tables/d10-price.sha256")
    fi
    python3 -B "$here/a28_reprice.py" "$out" "$data" --workers "$workers" --check
    python3 -B "$here/a28_pair.py" "$out" "$data" --workers "$workers" --check
    python3 -B "$here/a28_price_report.py" "$out" "$data" --check
else
    if [[ -e "$out/d10-prices.tsv" ]]; then
        echo "Found existing prices. Use --check to verify these files or build into a fresh directory." >&2
        exit 2
    fi
    if [[ ${A28_REFIT:-0} == 1 ]]; then
        "${A28_FIT_PYTHON:-python3}" -B "$here/a28_reprice.py" "$out" "$data" --workers "$workers"
    else
        (cd "$src" && sha256sum --quiet -c "$tables/d10-price.sha256")
        cp -- "$src"/d10-{prices,coefficients}.tsv "$out/"
        python3 -B "$here/a28_reprice.py" "$out" "$data" --workers "$workers" --check
    fi
    python3 -B "$here/a28_pair.py" "$out" "$data" --workers "$workers"
    python3 -B "$here/a28_price_report.py" "$out" "$data"
fi
python3 -B "$here/a28_tail_literal.py"
