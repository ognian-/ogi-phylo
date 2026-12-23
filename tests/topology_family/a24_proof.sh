#!/usr/bin/env bash
# Begin after a24_modes and a24_forecast. A numerical fit supplies proposals only.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=0
if [[ ${1:-} == --check ]]; then check=1; shift; fi
if (( $# < 1 || $# > 2 )); then
    echo "usage: $0 [--check] PROOF_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A24-B24
root=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
old=$root/larch3-A23-B23.7YViPMG3/proof
archive=$root/larch3-A24-B24.zSsgzIxi/proof
if (( ! check )); then mkdir -- "$1"; fi
work=$(realpath -e -- "$1")
(cd "$old" && sha256sum --quiet -c "$tables/d10-transfer.sha256" "$tables/d10-carry.sha256")
bash "$here/a24_forecast.sh" --check "$work/../forecast" "$root"
(cd "$work/../modes"
 cmp report.sha256 "$tables/d10-modes-report.sha256"
 cmp seal.sha256 "$tables/d10-modes-seal.sha256"
 sha256sum --quiet -c report.sha256 "$tables/d10-modes-compact.sha256"
 sed "s|  code/|  $here/|" seal.sha256 | sha256sum --quiet -c -)
verify_seal() (
    cd "$work"
    cmp sealed.sha256 "$tables/d10-orders.sha256"
    sed -E "s|  (a24_[^/]+)$|  $here/\\1|" sealed.sha256 | sha256sum --quiet -c -
)
verify_proof() (
    cd "$work"
    verify_seal
    sha256sum --quiet -c "$tables/d10-proof.sha256"
)
if ((check)); then verify_proof; exit; fi
"${CXX:-c++}" -std=c++20 -O3 -Wall -Wextra -fPIC -shared "$here/a23_bans.cpp" \
    -o "$work/bans.so" -lgmpxx -lgmp
export A23_BANS=$work/bans.so
fit=${A24_FIT_PYTHON:-python3}
fitting=${A24_REFIT:-0}
replay_prices() {
    local driver=$here/a24_$1.py name=$2
    shift 2
    if [[ $fitting == 1 ]]; then
        "$fit" -B "$driver" "$work" --data "$root" --fit "$@"
    else
        cp -- "$archive/trials-$name.tsv" "$work/"
    fi
    python3 -B "$driver" "$work" --data "$root" "$@"
}
python3 -B "$here/a24_volume.py"
python3 -B "$here/a23_guards.py"
python3 -B "$here/a24_guards.py"
replay_prices search initial
python3 -B "$here/a24_portfolio.py" "$work" plan --data "$root"
(cd "$work" && sha256sum menu.tsv common.tsv initial-order.tsv trials-initial.tsv
 cd "$here" && sha256sum a24_order_protocol.txt a24_portfolio.py) > "$work/sealed.sha256"
verify_seal
if [[ $fitting == 1 ]]; then
    "$fit" -B "$here/a24_portfolio.py" "$work" fit --data "$root"
else
    cp -- "$archive/trials-second.tsv" "$work/"
fi
for stage in test evaluate; do
    python3 -B "$here/a24_portfolio.py" "$work" "$stage" --data "$root"
done
for n in 0 1; do replay_prices threshold "outer$n" "$n"; done
python3 -B "$here/a24_transfer.py" "$work" --data "$root"
replay_prices residual residual
python3 -B "$here/a24_gate.py" "$work" --data "$root"
python3 -B "$here/a24_contrasts.py" "$work"
python3 -B "$here/a24_pressure.py" "$work" --data "$root"
python3 -B "$here/a24_assemble.py" "$work" both --data "$root"
replay_prices refresh refresh
python3 -B "$here/a24_finish.py" "$work"
verify_proof
