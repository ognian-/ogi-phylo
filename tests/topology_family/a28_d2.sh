#!/usr/bin/env bash
# A28 d2. Reconstruct the three conditioned parents and the 97-box upper.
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
pub=$repo/publication/A28-B28
prior=$repo/publication/A27-B27
data=$(realpath -e -- "$2")
(cd "$repo" && sha256sum --quiet -c "$prior/d2-references.sha256")
(cd "$data" && sha256sum --quiet -c "$prior/d2-sources.sha256")
(cd "$prior" && sha256sum --quiet -c d2-tables.sha256)
(cd "$data/larch3-A27-B27.vrbzyRru/d2" &&
    sha256sum --quiet -c "$prior/d2-histograms.sha256" "$prior/d2-tables.sha256")
if (( check )); then
    out=$(realpath -e -- "$1")
    (cd "$out" && sha256sum --quiet -c "$pub/d2-tables.sha256")
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    ln -s "$out/charts" "$work/charts"
else
    build=$(realpath -e -- "${A28_D2_BUILD:?set A28_D2_BUILD to the directory containing the joint test tools}")
    mkdir -p -- "$1"
    out=$(realpath -e -- "$1")
    work=$out
    mkdir -- "$out/charts"
    python3 -u "$here/a28_d2.py" "$data" "$out" "$build" | tee "$out/pairs.log"
    python3 -u "$here/a28_d2_exchange.py" "$data" "$out" "$build" | tee "$out/chain.log"
    python3 "$here/a28_d2_small.py" "$out" "$build" | tee "$out/small.log"
    {
        printf 'query\twork\tbytes\tnanoseconds\n'
        awk 'FNR>1' "$out"/{pair,chain,literal}-work.tsv | sort
    } > "$out/d2-cost.tsv"
fi
(cd "$out" && sha256sum --quiet -c "$pub/d2-histograms.sha256")
python3 -B "$here/a28_d2_small.py" "$work"
python3 -u "$here/a28_d2_report.py" "$data" "$work"
python3 -u "$here/a28_d2_verify.py" "$data" "$work"
(cd "$work" && sha256sum --quiet -c "$pub/d2-tables.sha256")
(cd "$pub" && sha256sum --quiet -c d2-tables.sha256)
