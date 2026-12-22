#!/usr/bin/env bash
# Seal forecasts before wave eight. Replay outcomes and exchanges before the price stage.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 wave|prices PROOF_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A20-B20
root=$(realpath -e -- "${3:-$here/../../../ogi-phylo-results}")
prior=$root/larch3-A20-B20.Y4qyDlQF/proof
if [[ $1 == wave ]]; then mkdir -- "$2"; fi
work=$(realpath -e -- "$2")
forecast=$work/../forecast
fit=${A20_FIT_PYTHON:-python3}
refit=${A20_REFIT:-0}
if [[ $1 == wave ]]; then
    if [[ $refit == 1 ]]; then
        "$fit" -B "$here/a20_wave.py" "$work" "$forecast" --data "$root"
    else
        cp -- "$prior"/{trials,leaves}-8.tsv "$work/"
    fi
    python3 -B "$here/a20_wave.py" "$work" "$forecast" --data "$root" --verify
    (cd "$work" && sha256sum --quiet -c "$tables/d10-forecast-proof.sha256")
    exit 0
fi
[[ $1 == prices ]] || exit 2
python3 -B "$here/a20_guards.py"
if [[ $refit == 1 ]]; then
    for task in learn fit; do
        "$fit" -B "$here/a20_crossprice.py" "$work" --data "$root" --mode "$task"
    done
else
    cp -- "$prior"/{pool,discovery,transfer,witnesses,lock-prices,separation,coherent-prices,all-pairs}.tsv "$work/"
    cp -- "$prior"/{trials,leaves}-{control,coupled}.tsv "$work/"
fi
python3 -B "$here/a20_crossprice.py" "$work" --data "$root" --mode verify
for task in transfer_audit exchange_price separate coherence allpairs continue; do
    if [[ $refit == 1 ]]; then
        "$fit" -B "$here/a20_$task.py" "$work" --data "$root"
    fi
    python3 -B "$here/a20_$task.py" "$work" --data "$root" --verify
done
python3 -B "$here/a20_examples.py" "$work" --data "$root"
(cd "$work" && sha256sum --quiet -c "$tables/d10-proof.sha256")
