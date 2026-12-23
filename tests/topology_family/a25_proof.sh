#!/usr/bin/env bash
# Requires the mode ledgers in the sibling modes/ directory.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
checking=0
if [[ ${1:-} == --check ]]; then checking=1; shift; fi
if (( $# < 1 || $# > 2 )); then
    echo "usage: $0 [--check] PROOF_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A25-B25
root=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
archive=$root/larch3-A25-B25.utnRMJaI/proof
if (( !checking )); then mkdir -- "$1"; fi
work=$(realpath -e -- "$1")
(cd "$work/../modes"
 cmp report.sha256 "$tables/d10-modes-report.sha256"
 cmp seal.sha256 "$tables/d10-modes-seal.sha256"
 sha256sum --quiet -c report.sha256
 sed -E "s|  (a25_[^/]+)$|  $here/\1|" seal.sha256 | sha256sum --quiet -c -)
(cd "$here" && sha256sum --quiet -c "$tables/d10-orders.sha256")
verify_proof() (
    cd "$work"
    cmp sealed.sha256 "$tables/d10-orders.sha256"
    sha256sum --quiet -c "$tables/d10-proof.sha256"
    python3 -B "$here/a25_balance.py" "$work" "$root"
)
if (( checking )); then verify_proof; exit; fi
cp -- "$tables/d10-orders.sha256" "$work/sealed.sha256"
"${CXX:-c++}" -std=c++20 -O3 -Wall -Wextra -fPIC -shared "$here/a23_bans.cpp" "$here/a25_bans.cpp" \
    -o "$work/fast.so" -lgmpxx -lgmp
export A23_BANS=$work/fast.so
for code in a23_bans a24_volume a24_guards a25_guards; do python3 -B "$here/$code.py"; done
for arm in TTLL LLTT TLTL TTTT LLLL exterior; do
    command=("$here/a25_search.py" "$work" "$arm" --data "$root")
    if [[ $arm == exterior ]]; then command=("$here/a25_exterior.py" "$work" --data "$root"); fi
    if [[ ${A25_REFIT:-0} == 1 ]]; then
        "${A25_FIT_PYTHON:-python3}" -B "${command[@]}" --fit
    else
        cp -- "$archive/trials-$arm.tsv" "$work/"
    fi
    python3 -B "${command[@]}"
done
python3 -B "$here/a25_work.py" "$work" --data "$root"
python3 -B "$here/a25_assemble.py" "$work" --data "$root"
verify_proof
python3 -B "$here/a25_balance_test.py" "$work" "$root"
