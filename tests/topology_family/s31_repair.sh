#!/usr/bin/env bash
# S31 optional research compiler. Keep the paired baseline in this build.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE
[[ $# == 3 ]] || { echo "usage: $0 TOOL|--check|--audit REPAIR_DIR RESULTS_ROOT" >&2; exit 2; }
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A31-B31
root=$(realpath -e -- "$3")
dest=$(realpath -m -- "$2")
src=$(realpath -e -- "$dest/../synthetic")
python=${PYTHON:-python3}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mode=run
case "$1" in
    --check|--audit)
        mode=${1#--}
        (cd "$dest" && sha256sum --quiet -c "$tables/s31-native-receipts.sha256")
        tool=$dest/larch3 ;;
    *) tool=$(realpath -e -- "$1"); mkdir -- "$dest"; cp -- "$tool" "$dest/larch3" ;;
esac
[[ -x $tool ]]
job=$dest
if [[ $mode == audit ]]; then job=$tmp; fi
if [[ $mode != check ]]; then
    "$python" -B "$t/s31_repair.py" "$tool" "$job/experiment" "$root" "$src" >"$job/experiment.log"
    "$python" -B "$t/s31_rescue.py" "$tool" "$job"
    "$python" -B "$t/s31_guard.py" "$tool" "$job"
    "$python" -B "$t/s31_boundary.py" "$tool" "$job"
    "$python" -B "$t/s31_insert.py" "$job"
    "$python" -B "$t/s31_bounds.py" "$job/experiment" "$root" "$src" "$job"
else
    "$python" -B "$t/s31_bounds.py" "$dest/experiment" "$root" "$src" "$tmp"
    cmp "$dest/s31-bounds.tsv" "$tmp/s31-bounds.tsv"
fi
for k in s31-guards s31-bounds s31-higher s31-singleton s31-boundary s31-larger s31-insert experiment/s31-repair experiment/s31-refusals; do
    cmp "$job/$k.tsv" "$tables/${k##*/}.tsv"
done
(cd "$job" && sha256sum --quiet -c "$tables/s31-outputs.sha256")
echo "S31 native family, mixed-weight exclusions and full-input prices verified"
