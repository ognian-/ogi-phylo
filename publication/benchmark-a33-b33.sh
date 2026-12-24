#!/usr/bin/env bash
# S33/A33/B33/T33/U33 research acquisition, sealed replay and optional deep audits.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A33-B33
t=$pub/../tests/topology_family
export PYTHON=${PYTHON:-python3}
export A33_FIT_PYTHON=${A33_FIT_PYTHON:-$PYTHON}
for name in PYTHON A33_FIT_PYTHON; do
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
        out=$root/larch3-A33-B33.E0k2xWC6
        tool=$root/larch3-A23-B23.7YViPMG3/integration/larch3 ;;
    --*) usage ;;
    *) (( $#>=2 && $#<=3 )) || usage
        root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
        tool=$(realpath -e -- "$1") ;;
esac
"$PYTHON" -B -c 'import numpy'
(cd -- "$pub/.." && sha256sum --quiet -c "$tables/methods.sha256")
(cd -- "$tables" && sha256sum --quiet -c tables.sha256)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
if [[ $mode == run ]]; then
    command -v zstd >/dev/null
    export A33_D2_BUILD
    A33_D2_BUILD=$(realpath -e -- "${A33_D2_BUILD:-$(dirname "$tool")}")
    [[ -x $A33_D2_BUILD/test_topology_family_joint_chain ]] || { echo "missing joint_chain" >&2; exit 1; }
    [[ -s $A33_D2_BUILD/CMakeCache.txt ]] || { echo "missing d2 build configuration" >&2; exit 1; }
    if [[ ${A33_REFIT:-0} == 1 ]]; then
        "$A33_FIT_PYTHON" -B -c 'import numpy, scipy.optimize, highspy'
    fi
    cmp "$tool" "$root/larch3-A23-B23.7YViPMG3/integration/larch3"
    mkdir -- "$2"
    out=$(realpath -e -- "$2")
    cd -- "$pub/.."
    sha256sum -- "$tool" > "$out/tool.sha256"
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
    cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
    bash "$t/u33.sh" "$out/unified" "$root"
    bash "$t/s33_positive.sh" "$out/positive" "$root"
    bash "$t/s33_separators.sh" "$out/separators" "$root"
    bash "$t/a33_proof.sh" "$out/proof" "$root"
    bash "$t/a33_d2.sh" "$out/d2" "$root"
    bash "$t/a33_d6.sh" "$out/d6" "$root"
    bash "$t/b33_enrich.sh" "$tool" "$out/enrichment" "$root"
    bash "$t/b33_reply.sh" "$out/replies" "$root"
    bash "$t/b33_distance.sh" "$out/distance" "$root"
    bash "$t/t33_live.sh" "$out/temporal" "$root"
fi
ports=$work/ports
if [[ $mode == run ]]; then ports=$out/ports; fi
mkdir -- "$ports"
"$PYTHON" -B "$t/s33_ports.py" "$out/distance" "$ports"
for name in s33-ports.tsv s33-port-support.tsv; do
    cmp "$ports/$name" "$tables/$name"
    cmp "$out/ports/$name" "$tables/$name"
done
cd -- "$out"
sha256sum --quiet -c "$pub/benchmark-a33-b33.sha256"
cmp scores/scores.tsv "$pub/A32-B32/scores.tsv"
cmp scores/scores.tsv "$tables/scores.tsv"
if [[ $mode != run ]]; then
    sha256sum --quiet -c "$tables/observations.sha256"
    for table in d2/d2-cost.tsv unified/u33-time.tsv unified/u33-deadlines.tsv unified/u33-steering-time.tsv \
                 unified/u33-packing-time.tsv unified/u33-cover-time.tsv unified/u33-return-time.tsv positive/s33-positive-clocks.tsv; do
        cmp "$table" "$tables/${table##*/}"
    done
    bash "$t/u33.sh" "--$mode" "$out/unified" "$root"
    bash "$t/s33_positive.sh" "--$mode" "$out/positive" "$root"
    bash "$t/s33_separators.sh" "--$mode" "$out/separators" "$root"
fi
if [[ $mode == audit ]]; then
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$work/scores" "$root"
    cmp "$work/scores/scores.tsv" scores/scores.tsv
    bash "$t/a33_proof.sh" --check "$out/proof" "$root"
    bash "$t/a33_d6.sh" --audit "$out/d6" "$root"
    bash "$t/t33_live.sh" --audit "$out/temporal" "$root"
else
    bash "$t/a33_proof.sh" --ledger "$out/proof" "$root"
    bash "$t/a33_d6.sh" --check "$out/d6" "$root"
    bash "$t/t33_live.sh" --check "$out/temporal" "$root"
fi
bash "$t/a33_d2.sh" --check "$out/d2" "$root"
bash "$t/b33_enrich.sh" --check "$out/enrichment" "$root"
bash "$t/b33_reply.sh" --check "$out/replies" "$root"
bash "$t/b33_distance.sh" --check "$out/distance" "$root"
"$PYTHON" -B "$t/a33_records.py" --check "$root" "$out/proof"
echo 'U33, S33, A33, B33 and T33 archive checks passed'
