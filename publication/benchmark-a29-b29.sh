#!/usr/bin/env bash
# A29/B29/T29/U29 research acquisition, sealed replay and optional deep audits.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A29-B29
t=$pub/../tests/topology_family
export PYTHON=${PYTHON:-python3}
export A29_FIT_PYTHON=${A29_FIT_PYTHON:-$PYTHON}
for name in PYTHON A29_FIT_PYTHON; do
    case ${!name} in /*) ;; */*) printf -v "$name" '%s/%s' "$PWD" "${!name}" ;; esac
done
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
        out=$root/larch3-A29-B29.mhdFDpuN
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
    export A29_D2_BUILD
    A29_D2_BUILD=$(realpath -e -- "${A29_D2_BUILD:-$(dirname "$tool")}")
    for program in joint_chain joint_prices; do
        [[ -x $A29_D2_BUILD/test_topology_family_$program ]] || { echo "missing $program" >&2; exit 1; }
    done
    if [[ ${A29_REFIT:-0} == 1 ]]; then
        "$A29_FIT_PYTHON" -B -c 'import numpy, scipy.optimize, highspy'
    fi
    cmp "$tool" "$root/larch3-A23-B23.7YViPMG3/integration/larch3"
    mkdir -- "$2"
    out=$(realpath -e -- "$2")
    cd -- "$pub/.."
    sha256sum -- "$tool" > "$out/tool.sha256"
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
    cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
    bash "$t/a29_proof.sh" "$out/proof" "$root"
    bash "$t/a29_d2.sh" "$out/d2" "$root"
    bash "$t/a29_d6.sh" "$out/d6" "$root"
    bash "$t/b29_enrich.sh" "$tool" "$out/enrichment" "$root"
    bash "$t/b29_reply.sh" "$out/replies" "$root"
    bash "$t/b29_distance.sh" "$out/distance" "$root"
    bash "$t/t29_founders.sh" "$tool" "$out/temporal" "$root"
    bash "$t/t29_live.sh" "$out/live" "$root"
    bash "$t/u29.sh" "$out/unified" "$root"
fi
cd -- "$out"
sha256sum --quiet -c "$pub/benchmark-a29-b29.sha256"
cmp scores/scores.tsv "$pub/A28-B28/scores.tsv"
cmp scores/scores.tsv "$tables/scores.tsv"
if [[ $mode != run ]]; then
    sha256sum --quiet -c "$tables/observations.sha256"
    (cd temporal/independent && sha256sum --quiet -c "$tables/t29-founder-independent.sha256")
    cmp d2/d2-cost.tsv "$tables/d2-cost.tsv"
fi
if [[ $mode == audit ]]; then
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$work/scores" "$root"
    cmp "$work/scores/scores.tsv" scores/scores.tsv
    bash "$t/a29_proof.sh" --check "$out/proof" "$root"
    bash "$t/a29_d6.sh" --audit "$out/d6" "$root"
    bash "$t/u29.sh" --audit "$out/unified" "$root"
    "$PYTHON" -B "$t/t29_founder_replay.py" native "$tool" "$out/temporal" "$root" "$work/normalized.tsv"
    cmp "$work/normalized.tsv" "$tables/t29-founder-normalized.tsv"
    bash "$t/t29_live.sh" --audit "$out/live" "$root"
    bash "$t/t29_live.sh" --native "$out/live" "$root"
else
    bash "$t/a29_proof.sh" --ledger "$out/proof" "$root"
    bash "$t/a29_d6.sh" --check "$out/d6" "$root"
    bash "$t/u29.sh" --check "$out/unified" "$root"
fi
bash "$t/a29_d2.sh" --check "$out/d2" "$root"
bash "$t/b29_enrich.sh" --check "$out/enrichment" "$root"
bash "$t/b29_reply.sh" --check "$out/replies" "$root"
bash "$t/b29_distance.sh" --check "$out/distance" "$root"
bash "$t/t29_founders.sh" --check "$out/temporal" "$root"
bash "$t/t29_live.sh" --check "$out/live" "$root"
"$PYTHON" -B "$t/a29_records.py" --check "$root" "$out/proof"
echo 'A29, B29, T29 and U29 archive checks passed'
