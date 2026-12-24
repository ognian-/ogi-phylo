#!/usr/bin/env bash
# A29 d2. Preserve the A28 observation classes, tariffs and all named bans.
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
pub=$repo/publication/A29-B29
prior=$repo/publication/A28-B28
base=$repo/publication/A27-B27
data=$(realpath -e -- "$2")
(cd "$repo" && sha256sum --quiet -c "$base/d2-references.sha256")
(cd "$data" && sha256sum --quiet -c "$base/d2-sources.sha256")
(cd "$base" && sha256sum --quiet -c d2-tables.sha256)
(cd "$data/larch3-A27-B27.vrbzyRru/d2" &&
    sha256sum --quiet -c "$base/d2-histograms.sha256" "$base/d2-tables.sha256")
(cd "$prior" && sha256sum --quiet -c d2-tables.sha256)
(cd "$data/larch3-A28-B28.6yV6R34x/d2" &&
    sha256sum --quiet -c "$prior/d2-histograms.sha256" "$prior/d2-tables.sha256")
(cd "$pub" && sha256sum --quiet -c d2-sources.sha256)
if (( check )); then
    out=$(realpath -e -- "$1")
    (cd "$out" && sha256sum --quiet -c "$pub/d2-tables.sha256")
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    ln -s "$out/charts" "$work/charts"
    ln -s "$out/d2-cost.tsv" "$work/d2-cost.tsv"
else
    build=$(realpath -e -- "${A29_D2_BUILD:?set A29_D2_BUILD to the directory containing the joint test tools}")
    mkdir -p -- "$1"
    out=$(realpath -e -- "$1")
    work=$out
    mkdir -- "$out/charts"
    python3 -u "$here/a29_d2.py" "$data" "$out" "$build" | tee "$out/chains.log"
fi
(cd "$out" && sha256sum --quiet -c "$pub/d2-histograms.sha256")
python3 -B "$here/a29_d2_small.py"
python3 -u "$here/a29_d2_report.py" "$data" "$work"
python3 -u "$here/a29_d2_verify.py" "$data" "$work"
(cd "$work" && sha256sum --quiet -c "$pub/d2-tables.sha256")
(cd "$pub" && sha256sum --quiet -c d2-tables.sha256)
