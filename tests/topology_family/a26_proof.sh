#!/usr/bin/env bash
# Rebuild the A26 candidate cover after checking the sibling cut receipts.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=0
if [[ ${1:-} == --check ]]; then check=1; shift; fi
if (( $# < 1 || $# > 2 )); then
    echo "usage: $0 [--check] PROOF_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A26-B26
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
archive=$data/larch3-A26-B26.aSa3Lwr5/proof
if (( !check )); then mkdir -- "$1"; fi
work=$(realpath -e -- "$1")
(cd "$here" && sha256sum --quiet -c "$tables/d10-method.sha256")
(cd "$work/../modes"
 cmp report.sha256 "$tables/d10-modes-report.sha256"
 cmp seal.sha256 "$tables/d10-modes-seal.sha256"
 sha256sum --quiet -c report.sha256)
(cd "$data/larch3-A25-B25.utnRMJaI/proof"
 grep -E '  (leaves-17|origins-17|filters)\.tsv$' "$tables/../A25-B25/d10-proof.sha256" |
     sha256sum --quiet -c -)
verify_proof() (
    cd "$work"
    if (( check )); then profile=--check-profile; else profile=--write-profile; fi
    python3 -B "$here/a26_balance.py" "$work" "$data" "$profile"
    sha256sum --quiet -c "$tables/d10-proof.sha256"
)
if (( check )); then verify_proof; exit; fi
"${CXX:-c++}" -std=c++20 -O3 -Wall -Wextra -fPIC -shared "$here/a23_bans.cpp" "$here/a25_bans.cpp" \
    -o "$work/fast.so" -lgmpxx -lgmp
export A23_BANS=$work/fast.so
py=${A26_VERIFY_PYTHON:-python3}
for code in a23_bans a24_volume a25_guards a26_guards; do "$py" -B "$here/$code.py"; done
for task in queue quote outer; do
    command=("$here/a26_queue.py" "$work" "$task" --data "$data")
    if [[ $task == outer ]]; then command=("$here/a26_outer.py" "$work" --data "$data"); fi
    if [[ ${A26_REFIT:-0} == 1 ]]; then
        "${A26_FIT_PYTHON:-python3}" -B "${command[@]}" --fit
    else
        cp -- "$archive/trials-$task.tsv" "$work/"
    fi
    "$py" -B "${command[@]}"
done
"$py" -B "$here/a26_focus.py" "$work" --data "$data"
"$py" -B "$here/a26_focus.py" "$work" --data "$data" --held
"$py" -B "$here/a26_work.py" "$work" --data "$data"
"$py" -B "$here/a26_assemble.py" "$work" --data "$data"
"$py" -B "$here/a26_impact.py" "$work"
"$py" -B "$here/a26_refresh.py" "$work" --data "$data"
verify_proof
python3 -B "$here/a26_balance_test.py" "$work" "$data"
