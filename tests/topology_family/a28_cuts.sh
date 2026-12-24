#!/usr/bin/env bash
# Whole-parent exclusions and a separate high-budget scalar follow-up.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
mode=run
case ${1:-} in
    --audit|--check) mode=${1#--}; shift ;;
esac
if (( $# != 2 )); then
    echo "usage: $0 [--check|--audit] OUTDIR/cuts RESULTS_ROOT" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A28-B28
data=$(realpath -e -- "$2")
src=$data/larch3-A28-B28.6yV6R34x/cuts
py=${PYTHON:-python3}
if [[ $mode == run ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
proof=$(realpath -e -- "$out/../proof")
if [[ $mode == run ]]; then
    work=$out
else
    src=$out
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
fi
fit=()
if [[ $mode == run && ${A28_REFIT:-0} == 1 ]]; then
    fit=(--fit)
    py=${A28_FIT_PYTHON:-$py}
else
    (cd -- "$src" && sha256sum --quiet -c "$tables/d10-cuts.sha256")
fi
if [[ $mode == check ]]; then
    "$py" -B "$here/a28_cut_report.py" "$src" "$proof" "$data" "$work"
    for r in "$work"/*.tsv; do cmp "$r" "$src/${r##*/}"; done
else
    if (( ! ${#fit[@]} )); then
        mkdir "$work"/{first,later,display,bridge}
        cp -- "$src"/{base,branches,points}.tsv "$work/"
        for phase in first later; do
            cp -- "$src/$phase"/{cuts,support-prices,support-points}.tsv "$work/$phase/"
        done
        cp -- "$src/display/prices.tsv" "$work/display/"
        cp -- "$src/bridge"/{cuts,prices,points}.tsv "$work/bridge/"
    fi
    "$py" -B "$here/a28_cut_branch.py" "$work" "$data" "${fit[@]}"
    for phase in first later; do
        "$py" -B "$here/a28_cut_retry.py" "$work" "$data" "$phase" "${fit[@]}"
    done
    for phase in display bridge; do
        "$py" -B "$here/a28_cut_$phase.py" "$work" "$data" "${fit[@]}"
    done
    "$py" -B "$here/a28_cut_round.py" "$work" "$proof" "$data" "$work"
    "$py" -B "$here/a28_cut_sparse.py" "$work" "$proof" "$data" "$work"
    "$py" -B "$here/a28_cut_report.py" "$work" "$proof" "$data" "$work"
    (cd -- "$work" && sha256sum --quiet -c "$tables/d10-cuts.sha256")
fi
"$py" -B "$here/a28_cut_literal.py"
for r in "$out"/{,*/}d10-cuts-*.tsv; do cmp "$r" "$tables/${r##*/}"; done
