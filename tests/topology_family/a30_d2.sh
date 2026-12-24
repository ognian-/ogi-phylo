#!/usr/bin/env bash
# A30 d2. Preserve the A29 incumbent on every unmeasured credit cell.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=0
if [[ ${1:-} == --check ]]; then
    check=1
    shift
fi
if (( $# != 2 )); then
    echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(cd -- "$here/../.." && pwd -P)
pub=$repo/publication/A30-B30
prior=$repo/publication/A29-B29
base=$repo/publication/A27-B27
data=$(realpath -e -- "$2")
(cd "$pub" && sha256sum --quiet -c d2-sources.sha256)
(cd "$prior" && sha256sum --quiet -c d2-sources.sha256)
(cd "$repo" && sha256sum --quiet -c "$base/d2-references.sha256")
(cd "$data" && sha256sum --quiet -c "$base/d2-sources.sha256")
for id in A27-B27.vrbzyRru A28-B28.6yV6R34x A29-B29.mhdFDpuN; do
    source_dir=$repo/publication/${id%%.*}
    (cd "$source_dir" && sha256sum --quiet -c d2-tables.sha256)
    (cd "$data/larch3-$id/d2" &&
        sha256sum --quiet -c "$source_dir/d2-histograms.sha256" "$source_dir/d2-tables.sha256")
done
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
if (( check )); then
    out=$(realpath -e -- "$1")
    (cd "$out" && sha256sum --quiet -c "$pub/d2-tables.sha256")
    work=$scratch
    ln -s "$out/charts" "$work/charts"
    ln -s "$out/d2-cost.tsv" "$work/d2-cost.tsv"
    python3 -u "$here/a30_d2_small.py" "$out"
else
    build=$(realpath -e -- "${A30_D2_BUILD:?set A30_D2_BUILD to the research build directory}")
    mkdir -p -- "$1"
    out=$(realpath -e -- "$1")
    work=$out
    mkdir -- "$out/charts"
    bash "$here/a30_d2_build.sh" "$build" "$scratch/tail"
    python3 -u "$here/a30_d2_small.py" "$out" "$scratch/tail"
    python3 -u "$here/a30_d2.py" "$data" "$out" "$build" "$scratch/tail" | tee "$out/chains.log"
fi
(cd "$out" && sha256sum --quiet -c "$pub/d2-histograms.sha256")
python3 -u "$here/a30_d2_report.py" "$data" "$work"
python3 -u "$here/a30_d2_verify.py" "$data" "$work"
(cd "$work" && sha256sum --quiet -c "$pub/d2-tables.sha256")
(cd "$pub" && sha256sum --quiet -c d2-tables.sha256)
