#!/usr/bin/env bash
# A30/B30/T30/U30 research acquisition, sealed replay and optional deep audits.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A30-B30
t=$pub/../tests/topology_family
export PYTHON=${PYTHON:-python3}
export A30_FIT_PYTHON=${A30_FIT_PYTHON:-$PYTHON}
for name in PYTHON A30_FIT_PYTHON; do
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
        out=$root/larch3-A30-B30.H0IyfLus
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
    export A30_D2_BUILD
    A30_D2_BUILD=$(realpath -e -- "${A30_D2_BUILD:-$(dirname "$tool")}")
    [[ -x $A30_D2_BUILD/test_topology_family_joint_chain ]] || { echo "missing joint_chain" >&2; exit 1; }
    [[ -s $A30_D2_BUILD/CMakeCache.txt ]] || { echo "missing d2 build configuration" >&2; exit 1; }
    if [[ ${A30_REFIT:-0} == 1 ]]; then
        "$A30_FIT_PYTHON" -B -c 'import numpy, scipy.optimize, highspy'
    fi
    cmp "$tool" "$root/larch3-A23-B23.7YViPMG3/integration/larch3"
    mkdir -- "$2"
    out=$(realpath -e -- "$2")
    cd -- "$pub/.."
    sha256sum -- "$tool" > "$out/tool.sha256"
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
    cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
    bash "$t/a30_proof.sh" "$out/proof" "$root"
    bash "$t/a30_d2.sh" "$out/d2" "$root"
    bash "$t/a30_d6.sh" "$out/d6" "$root"
    bash "$t/b30_enrich.sh" "$tool" "$out/enrichment" "$root"
    bash "$t/b30_reply.sh" "$out/replies" "$root"
    bash "$t/b30_distance.sh" "$out/distance" "$root"
    bash "$t/t30_founders.sh" "$tool" "$out/temporal" "$root"
    bash "$t/t30_live.sh" "$out/live" "$root"
    bash "$t/u30.sh" "$out/unified" "$root"
fi
cd -- "$out"
sha256sum --quiet -c "$pub/benchmark-a30-b30.sha256"
cmp scores/scores.tsv "$pub/A29-B29/scores.tsv"
cmp scores/scores.tsv "$tables/scores.tsv"
if [[ $mode != run ]]; then
    sha256sum --quiet -c "$tables/observations.sha256"
    (cd temporal/independent && sha256sum --quiet -c "$tables/t30-founder-independent.sha256")
    cmp d2/d2-cost.tsv "$tables/d2-cost.tsv"
    cmp live/t30-forecast-measured.tsv "$tables/t30-forecast-measured.tsv"
    cmp unified/clock-summary.tsv "$tables/clock-summary.tsv"
fi
if [[ $mode == audit ]]; then
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$work/scores" "$root"
    cmp "$work/scores/scores.tsv" scores/scores.tsv
    bash "$t/a30_proof.sh" --check "$out/proof" "$root"
    bash "$t/a30_d6.sh" --audit "$out/d6" "$root"
    bash "$t/u30.sh" --audit "$out/unified" "$root"
    "$PYTHON" -B "$t/t30_founder_replay.py" native "$tool" "$out/temporal" "$root" "$work/normalized.tsv"
    cmp "$work/normalized.tsv" "$tables/t30-founder-normalized.tsv"
    # The live audit already reissues the native charts and donor calls.
    bash "$t/t30_live.sh" --audit "$out/live" "$root"
else
    bash "$t/a30_proof.sh" --ledger "$out/proof" "$root"
    bash "$t/a30_d6.sh" --check "$out/d6" "$root"
    bash "$t/u30.sh" --check "$out/unified" "$root"
fi
bash "$t/a30_d2.sh" --check "$out/d2" "$root"
bash "$t/b30_enrich.sh" --check "$out/enrichment" "$root"
bash "$t/b30_reply.sh" --check "$out/replies" "$root"
bash "$t/b30_distance.sh" --check "$out/distance" "$root"
bash "$t/t30_founders.sh" --check "$out/temporal" "$root"
bash "$t/t30_live.sh" --check "$out/live" "$root"
"$PYTHON" -B "$t/a30_records.py" --check "$root" "$out/proof"
echo 'A30, B30, T30 and U30 archive checks passed'
