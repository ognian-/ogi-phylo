#!/usr/bin/env bash
# A31 d10 signed counts, integer covers, and small charged projections.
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
tables=$here/../../publication/A31-B31
data=$(realpath -e -- "$2")
src=$data/larch3-A31-B31.hrSfmI5A/proof
if [[ $mode == build ]]; then mkdir -p -- "$1"; fi
out=$(realpath -e -- "$1")
py=${PYTHON:-python3}
solve=${A31_FIT_PYTHON:-$py}
function verify_archived_d10() {
    (cd -- "$src" && sha256sum --quiet -c "$tables/d10-proof.sha256")
}
if [[ $out == "$src" && $mode != build ]]; then
    verify_archived_d10
    for name in cores grid groups integer pressures priorities projected stages supports targets volume work; do
        cmp -- "$out/d10-$name.tsv" "$tables/d10-$name.tsv"
    done
fi
if [[ $mode == check ]]; then
    "$py" -B "$here/a31_proof.py" "$out" "$data"
elif [[ $mode == build ]]; then
    fit=()
    if [[ -e "$out/front" || -e "$out/extension" || -e "$out/limits.tsv" ]]; then
        echo 'Use a fresh output directory or --check for an existing run.' >&2
        exit 2
    fi
    screening=measure
    if [[ ${A31_REFIT:-0} == 1 ]]; then
        pricing=fit
        fit=(--fit)
    else
        verify_archived_d10
        pricing=measure
        for name in front extension follow; do
            mkdir -- "$out/$name"
            cp -- "$src/$name/"*.tsv "$out/$name/"
        done
        for name in common node; do
            cp -- "$src/$name-"{prices,fit-times}.tsv "$out/"
        done
        solve=$py
    fi
    "$solve" -B "$here/a31_frontier.py" "$out" "$data" "${fit[@]}"
    "$solve" -B "$here/a31_frontier.py" "$out" "$data" --extend "${fit[@]}"
    "$solve" -B "$here/a31_follow.py" "$out" "$data" "${fit[@]}"
    "$py" -B "$here/a31_grid.py" "$out" "$data"
    "$py" -B "$here/a31_mass.py" "$out" "$data"
    "$solve" -B "$here/a31_groups.py" "$out" "$data" "$pricing"
    "$py" -B "$here/a31_screen.py" "$out" "$data" "$screening"
    "$solve" -B "$here/a31_refine.py" "$out" "$data" "$pricing"
    "$py" -B "$here/a31_moment.py" "$out" measure
    "$py" -B "$here/a31_report.py" "$out" "$data"
else
    "$py" -B "$here/a31_report.py" "$out" "$data" --check
fi
"$py" -B "$here/a31_literal.py"
