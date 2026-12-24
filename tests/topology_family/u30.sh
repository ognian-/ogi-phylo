#!/usr/bin/env bash
# The prospective walk, exploratory closures, signed frontier and donor exchange.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
mode=run
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
if (( $# != 2 )); then
    echo "usage: $0 [--check|--audit] UNIFIED_DIR RESULTS_ROOT" >&2
    exit 2
fi
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A30-B30
data=$(realpath -e -- "$2")
src=$data/larch3-A30-B30.H0IyfLus/unified
py=${PYTHON:-python3}
solve=${A30_FIT_PYTHON:-$py}
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
if [[ $mode == run ]]; then mkdir -- "$1"; fi
run=$(realpath -e -- "$1")
archive=$(dirname -- "$run")
verify_unified() {
    (cd -- "$1" && sha256sum --quiet -c "$tables/u30-receipts.sha256")
}
if [[ $mode != run ]]; then
    src=$run
    verify_unified "$src"
    if [[ $mode == audit ]]; then
        run=$work/unified
        mkdir "$run"
    fi
fi
if [[ $mode != check ]]; then
    cp "$t/u30_protocol.txt" "$run/registered.txt"
    (cd "$run" && sha256sum registered.txt >protocol.sha256)
    cp "$t/u30_suffix.txt" "$run/suffix.txt"
    "${CXX:-c++}" -std=c++20 -O3 -march=native "$t/u30_literal.cpp" -o "$work/literal"
    "$py" -B "$t/u30_run.py" "$run/walk" "$data"
    "$py" -B "$t/u30_oracle.py" "$run/walk" "$data" "$work/literal"
    "$py" -B "$t/u30_report.py" "$run/walk" "$run"
    "$py" -B "$t/u30_suffix.py" "$run/suffix" "$data"
    "$py" -B "$t/u30_axis.py" "$run/axis" "$data"
    "$py" -B "$t/u30_filter.py" "$run/filter" "$data"
    "$py" -B "$t/u30_axis.py" "$run/screen" "$data" --screen
    "$py" -B "$t/u30_joint.py" "$run/joint" "$data"
    "$py" -B "$t/u30_budget.py" "$run" --acquire "$data"
    "$py" -B "$t/u30_payments.py" "$archive" "$data" "$run/payments"
    if [[ $mode == run && ${A30_REFIT:-0} == 1 ]]; then
        "$solve" -B "$t/u30_frontier.py" "$run/frontier" "$data" --fit
        "$solve" -B "$t/u30_frontier.py" "$run/leaders" "$data" --fit --leaders
        "$solve" -B "$t/u30_groups.py" "$run/groups" "$data" --fit
        "$py" -B "$t/u30_groups.py" "$run/groups" "$data" --fill
    else
        verify_unified "$src"
        for study in frontier leaders groups; do
            mkdir "$run/$study"
            cp "$src/$study/"*.tsv "$run/$study/"
        done
    fi
    "$py" -B "$t/u30_frontier.py" "$run/frontier" "$data"
    "$py" -B "$t/u30_frontier.py" "$run/leaders" "$data" --leaders
    "$py" -B "$t/u30_groups.py" "$run/groups" "$data"
    "$py" -B "$t/u30_population.py" "$run" "$archive/proof" "$run"
    verify_unified "$run"
    "$py" -B "$t/u30_check.py" "$run" --graft "$data"
else
    "$py" -B "$t/u30_check.py" "$run"
    "$py" -B "$t/u30_budget.py" "$run"
    "$py" -B "$t/u30_payments.py" "$archive" "$data" "$work/payments"
    for file in "$work/payments/"*.tsv; do cmp "$file" "$run/payments/${file##*/}"; done
fi
cmp "$run/registered.txt" "$t/u30_protocol.txt"
cmp "$run/suffix.txt" "$t/u30_suffix.txt"
"$py" -B "$t/u30_report.py" "$run/walk" "$work"
"$py" -B "$t/u30_population.py" "$run" "$archive/proof" "$work"
for file in "$work/"*.tsv; do cmp "$file" "$run/${file##*/}"; done
for file in "$tables"/u30-*.tsv; do
    find "$run" -maxdepth 2 -name "${file##*/}" -print >"$work/matches"
    [[ $(wc -l <"$work/matches") == 1 ]]
    cmp "$file" "$(cat "$work/matches")"
done
echo "U30 $mode passed"
