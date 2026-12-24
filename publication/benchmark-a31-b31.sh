#!/usr/bin/env bash
# S31/A31/B31/T31/U31 research acquisition, sealed replay and optional deep audits.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A31-B31
t=$pub/../tests/topology_family
export PYTHON=${PYTHON:-python3}
export A31_FIT_PYTHON=${A31_FIT_PYTHON:-$PYTHON}
for name in PYTHON A31_FIT_PYTHON; do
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
        out=$root/larch3-A31-B31.hrSfmI5A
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
    # Compare against the historical native instrument on its original
    # jobs. Only S31 needs the new optional research compiler.
    compiler=$(realpath -e -- "${S31_TOOL:-$root/larch3-A31-B31.hrSfmI5A/repair/larch3}")
    [[ -x $compiler ]]
    export A31_D2_BUILD
    A31_D2_BUILD=$(realpath -e -- "${A31_D2_BUILD:-$(dirname "$tool")}")
    [[ -x $A31_D2_BUILD/test_topology_family_joint_chain ]] || { echo "missing joint_chain" >&2; exit 1; }
    [[ -s $A31_D2_BUILD/CMakeCache.txt ]] || { echo "missing d2 build configuration" >&2; exit 1; }
    if [[ ${A31_REFIT:-0} == 1 ]]; then
        "$A31_FIT_PYTHON" -B -c 'import numpy, scipy.optimize, highspy'
    fi
    cmp "$tool" "$root/larch3-A23-B23.7YViPMG3/integration/larch3"
    mkdir -- "$2"
    out=$(realpath -e -- "$2")
    cd -- "$pub/.."
    sha256sum -- "$tool" > "$out/tool.sha256"
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
    cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
    bash "$t/s31_census.sh" "$out/synthetic" "$root"
    bash "$t/s31_repair.sh" "$compiler" "$out/repair" "$root"
    bash "$t/u31.sh" "$out/unified" "$root"
    bash "$t/a31_proof.sh" "$out/proof" "$root"
    bash "$t/a31_d2.sh" "$out/d2" "$root"
    bash "$t/a31_d6.sh" "$out/d6" "$root"
    bash "$t/b31_enrich.sh" "$tool" "$out/enrichment" "$root"
    bash "$t/b31_reply.sh" "$out/replies" "$root"
    bash "$t/b31_distance.sh" "$out/distance" "$root"
    bash "$t/t31_founders.sh" "$tool" "$out/temporal" "$root"
    bash "$t/t31_live.sh" "$out/live" "$root"
    "$PYTHON" -B "$t/t31_payments.py" "$out" "$root"
    "$PYTHON" -B "$t/t31_forecast_power.py" "$out" "$root"
fi
cd -- "$out"
sha256sum --quiet -c "$pub/benchmark-a31-b31.sha256"
cmp scores/scores.tsv "$pub/A30-B30/scores.tsv"
cmp scores/scores.tsv "$tables/scores.tsv"
if [[ $mode != run ]]; then
    sha256sum --quiet -c "$tables/observations.sha256"
    cmp d2/d2-cost.tsv "$tables/d2-cost.tsv"
    cmp live/t31-forecast-measured.tsv "$tables/t31-forecast-measured.tsv"
    cmp unified/u31-time.tsv "$tables/u31-time.tsv"
    cmp unified/u31-deadlines.tsv "$tables/u31-deadlines.tsv"
fi
if [[ $mode == audit ]]; then
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$work/scores" "$root"
    cmp "$work/scores/scores.tsv" scores/scores.tsv
    bash "$t/s31_repair.sh" --audit "$out/repair" "$root"
    bash "$t/a31_proof.sh" --check "$out/proof" "$root"
    bash "$t/a31_d6.sh" --audit "$out/d6" "$root"
    bash "$t/u31.sh" --audit "$out/unified" "$root"
    "$PYTHON" -B "$t/t31_founder_replay.py" native "$tool" "$out/temporal" "$root" "$work/normalized.tsv"
    cmp "$work/normalized.tsv" "$out/temporal/independent/t31-founder-normalized.tsv"
    # The live audit already reissues the native charts and donor calls.
    bash "$t/t31_live.sh" --audit "$out/live" "$root"
else
    bash "$t/a31_proof.sh" --ledger "$out/proof" "$root"
    bash "$t/a31_d6.sh" --check "$out/d6" "$root"
    if [[ $mode == check ]]; then
        bash "$t/s31_repair.sh" --check "$out/repair" "$root"
        bash "$t/u31.sh" --check "$out/unified" "$root"
    fi
fi
bash "$t/s31_census.sh" --check "$out/synthetic" "$root"
bash "$t/a31_d2.sh" --check "$out/d2" "$root"
bash "$t/b31_enrich.sh" --check "$out/enrichment" "$root"
bash "$t/b31_reply.sh" --check "$out/replies" "$root"
bash "$t/b31_distance.sh" --check "$out/distance" "$root"
bash "$t/t31_founders.sh" --check "$out/temporal" "$root"
bash "$t/t31_live.sh" --check "$out/live" "$root"
"$PYTHON" -B "$t/t31_payments.py" --check "$out" "$root"
"$PYTHON" -B "$t/t31_forecast_power.py" --check "$out" "$root"
"$PYTHON" -B "$t/a31_records.py" --check "$root" "$out/proof"
echo 'S31, A31, B31, T31 and U31 archive checks passed'
