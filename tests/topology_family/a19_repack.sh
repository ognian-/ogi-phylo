#!/usr/bin/env bash
# Replay A19 d10 Python evidence. Only a fresh refit needs SciPy.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
if (( $# < 1 || $# > 2 )); then
    echo "usage: $0 NEW_DIR [RESULTS_ROOT]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
out=$1
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
archive=$data/larch3-A19-B19.eMcgLgLA/repacking
pins=$here/../../publication/A19-B19/d10-repack.sha256
mkdir -- "$out"
python3 -B "$here/a19_repack.py" "$out" --data "$data"
if [[ ${A19_REFIT:-0} == 1 ]]; then
    fit_python=${A19_FIT_PYTHON:-python3}
    "$fit_python" -B "$here/a19_repack_fit.py" "$out" --data "$data"
    python3 -B "$here/a19_repack_check.py" "$out" --data "$data"
    "$fit_python" -B "$here/a19_repack_cuts.py" "$out" --data "$data"
    "$fit_python" -B "$here/a19_repack_branch.py" "$out" --data "$data" --waves 0 64 24
    "$fit_python" -B "$here/a19_repack_pairtest.py" "$out" --data "$data"
else
    for name in prices pair-use cores-minimum cores-deletion cuts cut-prices trials-{1..3} leaves-{1..3} without-pairs; do
        cp -- "$archive/$name.tsv" "$out/"
    done
fi
python3 -B "$here/a19_repack_report.py" "$out" --data "$data"
(cd -- "$out" && sha256sum --quiet -c "$pins")
