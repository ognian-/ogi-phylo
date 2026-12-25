#!/usr/bin/env bash
# S35/A35/B35/T35/U35 research acquisition, sealed replay and optional deep audits.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A35-B35
t=$pub/../tests/topology_family
export PYTHON=${PYTHON:-python3}
export A35_FIT_PYTHON=${A35_FIT_PYTHON:-$PYTHON}
for name in PYTHON A35_FIT_PYTHON; do
    case ${!name} in /*) ;; */*) printf -v "$name" '%s/%s' "$PWD" "${!name}" ;; esac
done
# Legacy replay helpers that invoke python3 directly should see the
# same NumPy environment as the main entry point.
if [[ $PYTHON == /* && -x ${PYTHON%/*}/python3 ]]; then
    export PATH="${PYTHON%/*}:$PATH"
fi
usage() {
    echo "usage: $0 TOOL NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check|--audit [RESULTS_ROOT]" >&2
    exit 2
}
mode=run
case ${1:-} in
    --check|--audit)
        (( $#<=2 )) || usage
        mode=${1#--}
        root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
        out=$root/larch3-A35-B35.uaa3dHT0
        tool=$root/larch3-A23-B23.7YViPMG3/integration/larch3 ;;
    --*) usage ;;
    *) (( $#>=2 && $#<=3 )) || usage
        root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
        tool=$(realpath -e -- "$1") ;;
esac
"$PYTHON" -B -c 'from hashlib import file_digest; import numpy'
(cd -- "$pub/.." && sha256sum --quiet -c "$tables/methods.sha256")
(cd -- "$tables" && sha256sum --quiet -c tables.sha256)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
if [[ $mode == run ]]; then
    command -v zstd >/dev/null
    export A35_D2_BUILD
    A35_D2_BUILD=$(realpath -e -- "${A35_D2_BUILD:-$(dirname "$tool")}")
    [[ -s $A35_D2_BUILD/CMakeCache.txt ]] || { echo "missing d2 build configuration" >&2; exit 1; }
    if [[ ${A35_REFIT:-0} == 1 ]]; then
        "$A35_FIT_PYTHON" -B -c 'import numpy, scipy.optimize, highspy'
    fi
    cmp "$tool" "$root/larch3-A23-B23.7YViPMG3/integration/larch3"
    mkdir -- "$2"
    out=$(realpath -e -- "$2")
    cd -- "$pub/.."
    sha256sum -- "$tool" > "$out/tool.sha256"
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
    cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
    bash "$t/u35.sh" "$out/unified" "$root"
    bash "$t/u35_obstructions.sh" "$out/obstructions"
    bash "$t/s35_positive.sh" "$out/positive" "$root"
    bash "$t/s35_separators.sh" "$out/separators" "$root"
    bash "$t/a35_proof.sh" "$out/proof" "$root"
    bash "$t/a35_d2.sh" "$out/d2" "$root"
    bash "$t/a35_d6.sh" "$out/d6" "$root"
    bash "$t/b35_enrich.sh" "$tool" "$out/enrichment" "$root"
    bash "$t/b35_reply.sh" "$out/replies" "$root"
    bash "$t/b35_distance.sh" "$out/distance" "$root"
    bash "$t/t35_live.sh" "$out/temporal" "$root"
    mkdir -- "$out/refill"
    "$PYTHON" -B "$t/u35_refill.py" "$root" "$out/temporal" "$out/refill"
fi
cd -- "$out"
sha256sum --quiet -c "$pub/benchmark-a35-b35.sha256"
cmp scores/scores.tsv "$pub/A34-B34/scores.tsv"
cmp scores/scores.tsv "$tables/scores.tsv"
if [[ $mode != run ]]; then
    sha256sum --quiet -c "$tables/observations.sha256"
    for table in d2/d2-cost.tsv unified/u35-time.tsv unified/u35-*-time.tsv; do
        cmp "$table" "$tables/${table##*/}"
    done
    bash "$t/u35.sh" "--$mode" "$out/unified" "$root"
    bash "$t/u35_obstructions.sh" "--$mode" "$out/obstructions"
    bash "$t/s35_positive.sh" "--$mode" "$out/positive" "$root"
    bash "$t/s35_separators.sh" "--$mode" "$out/separators" "$root"
fi
if [[ $mode == audit ]]; then
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$work/scores" "$root"
    cmp "$work/scores/scores.tsv" scores/scores.tsv
    bash "$t/a35_proof.sh" --check "$out/proof" "$root"
    bash "$t/a35_d6.sh" --audit "$out/d6" "$root"
    bash "$t/t35_live.sh" --audit "$out/temporal" "$root"
else
    bash "$t/a35_proof.sh" --ledger "$out/proof" "$root"
    bash "$t/a35_d6.sh" --check "$out/d6" "$root"
    bash "$t/t35_live.sh" --check "$out/temporal" "$root"
fi
bash "$t/a35_d2.sh" --check "$out/d2" "$root"
bash "$t/b35_enrich.sh" --check "$out/enrichment" "$root"
bash "$t/b35_reply.sh" --check "$out/replies" "$root"
bash "$t/b35_distance.sh" --check "$out/distance" "$root"
if [[ $mode != run ]]; then
    "$PYTHON" -B "$t/u35_refill.py" "$root" "$out/temporal" "$work"
    for book in u35-refill.tsv u35-quotes.tsv; do
        cmp "$work/$book" "$out/refill/$book"
        cmp "$work/$book" "$tables/$book"
    done
fi
"$PYTHON" -B "$t/a35_records.py" --check "$root" "$out/proof"
echo 'U35, S35, A35, B35 and T35 archive checks passed'
