#!/usr/bin/env bash
# Verify or reconstruct both the signed cover and the scalar caps on its parents.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
mode=build
case ${1:-} in
    --check|--prices) mode=${1#--}; shift ;;
esac
if (( $# != 2 )); then echo "usage: $0 [--check|--prices] CAMPAIGN RESULTS_ROOT" >&2;exit 2;fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A27-B27
run=$(realpath -e -- "$1")
data=$(realpath -e -- "$2")
src=$data/larch3-A27-B27.vrbzyRru
moment=$run/moment
proof=$run/proof
(cd "$run/modes"
    cmp report.sha256 "$tables/d10-modes-report.sha256"
    sha256sum --quiet -c report.sha256)
verify() {
    (cd "$run" && sha256sum --quiet -c "$tables/d10-proof.sha256")
    python3 -B "$here/a27_assemble.py" "$proof" "$data" --check
    python3 -B "$here/a27_literal.py"
    python3 -B "$here/a27_soft.py"
}
replay_prices() {
    python3 -B "$here/a27_moment.py" "$moment" "$data" --workers "${A27_WORKERS:-1}"
    for module in a27_retarget a27_events a27_panel;do
        python3 -B "$here/$module.py" "$moment" "$data"
    done
}
if [[ $mode != build ]]; then
    verify
    if [[ $mode == prices ]]; then replay_prices; fi
    exit 0
fi
mkdir -- "$proof" "$moment" "$moment/residual"
"${CXX:-c++}" -std=c++20 -O3 -Wall -Wextra -fPIC -shared "$here/a23_bans.cpp" "$here/a25_bans.cpp" \
    -o "$proof/fast.so" -lgmpxx -lgmp
export A23_BANS=$proof/fast.so
for code in a23_bans a24_volume a26_guards;do python3 -B "$here/$code.py";done
python3 -B "$here/a27_queue.py" "$proof" --data "$data"
if [[ ${A27_REFIT:-0} == 1 ]]; then
    rmdir "$moment/residual"
    for module in a27_moment a27_retarget a27_events a27_panel;do
        "${A27_FIT_PYTHON:-python3}" -B "$here/$module.py" "$moment" "$data" --fit
    done
else
    cp -- "$src"/moment/*.tsv "$moment/"
    cp -- "$src"/moment/residual/*.tsv "$moment/residual/"
fi
replay_prices
python3 -B "$here/a27_assemble.py" "$proof" "$data"
verify
python3 -B "$here/a27_ledger_test.py" "$run" "$data"
