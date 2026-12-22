#!/usr/bin/env bash
# Exact replay, or optionally rebuild all LP proposals with the pinned SciPy release.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
stage=both
case ${1:-} in
    --check|--lock|--finish) stage=${1#--}; shift ;;
esac
if (( $# < 1 || $# > 3 )); then
    echo "usage: $0 [--lock|--finish|--check] FORECAST_DIR [RESULTS_ROOT] [PROOF_DIR]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
out=$1
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
a19=$data/larch3-A19-B19.eMcgLgLA
a20=$data/larch3-A20-B20.Y4qyDlQF
proof=${3:-$out/../proof}
if [[ $stage == both && $# -lt 3 ]]; then proof=$a20/proof; fi
pins=$here/../../publication/A20-B20/d10-forecast
(cd -- "$a19" && sha256sum --quiet -c "$here/../../publication/A19-B19/d10-binary.sha256")
(cd -- "$a19/repacking" && sha256sum --quiet -c "$here/../../publication/A19-B19/d10-repack.sha256")
if [[ $stage != lock ]]; then
    (cd -- "$proof" && sha256sum --quiet -c "$pins-proof.sha256")
fi
if [[ $stage == check ]]; then
    (cd -- "$out" && sha256sum --quiet -c "$pins-locks.sha256" && sha256sum --quiet -c "$pins.sha256")
    exit 0
fi
if [[ $stage != finish ]]; then
    mkdir -- "$out"
else
    (cd -- "$out" && sha256sum --quiet -c "$pins-locks.sha256")
fi
python=python3
args=()
if [[ ${A20_REFIT:-0} == 1 ]]; then
    python=${A20_FIT_PYTHON:-python3}
    args=(--refit)
elif [[ $stage != finish ]]; then
    cp -- "$a20/forecast"/inputs-*.tsv "$out/"
fi
"$python" -B "$here/a20_forecast_replay.py" "$out" "$data" "$proof" "$pins-locks.sha256" "$stage" "${args[@]}"
(cd -- "$out" && sha256sum --quiet -c "$pins-locks.sha256")
if [[ $stage != lock ]]; then
    cut -f1-15 "$out/d10-forecast.tsv" >"$out/d10-forecast-summary.tsv"
    (cd -- "$out" && sha256sum --quiet -c "$pins.sha256")
fi
