#!/usr/bin/env bash
# S32/A32/B32/T32/U32 research acquisition, sealed replay and optional deep audits.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A32-B32
t=$pub/../tests/topology_family
export PYTHON=${PYTHON:-python3}
export A32_FIT_PYTHON=${A32_FIT_PYTHON:-$PYTHON}
for name in PYTHON A32_FIT_PYTHON; do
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
        out=$root/larch3-A32-B32.KvjqtxmH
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
    # jobs. Only S32 needs the S31 research compiler.
    compiler=$(realpath -e -- "${S32_TOOL:-$root/larch3-A31-B31.hrSfmI5A/repair/larch3}")
    [[ -x $compiler ]]
    export S32_TOOL=$compiler
    export A32_D2_BUILD
    A32_D2_BUILD=$(realpath -e -- "${A32_D2_BUILD:-$(dirname "$tool")}")
    [[ -x $A32_D2_BUILD/test_topology_family_joint_chain ]] || { echo "missing joint_chain" >&2; exit 1; }
    [[ -s $A32_D2_BUILD/CMakeCache.txt ]] || { echo "missing d2 build configuration" >&2; exit 1; }
    if [[ ${A32_REFIT:-0} == 1 ]]; then
        "$A32_FIT_PYTHON" -B -c 'import numpy, scipy.optimize, highspy'
    fi
    cmp "$tool" "$root/larch3-A23-B23.7YViPMG3/integration/larch3"
    mkdir -- "$2"
    out=$(realpath -e -- "$2")
    cd -- "$pub/.."
    sha256sum -- "$tool" > "$out/tool.sha256"
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
    cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
    bash "$t/u32.sh" "$out/unified" "$root"
    bash "$t/s32_insert.sh" "$out/insertion" "$root"
    "$PYTHON" -B "$t/u32_support.py" "$out/unified" "$out/insertion" "$out/marginals" >"$out/support.log"
    bash "$t/s32_separators.sh" "$out/separators" "$root"
    bash "$t/a32_proof.sh" "$out/proof" "$root"
    bash "$t/a32_d2.sh" "$out/d2" "$root"
    bash "$t/a32_d6.sh" "$out/d6" "$root"
    bash "$t/b32_enrich.sh" "$tool" "$out/enrichment" "$root"
    bash "$t/b32_reply.sh" "$out/replies" "$root"
    bash "$t/b32_distance.sh" "$out/distance" "$root"
    bash "$t/t32_live.sh" "$out/temporal" "$root"
    bash "$t/t32_fan.sh" "$out/temporal" "$root"
fi
cd -- "$out"
sha256sum --quiet -c "$pub/benchmark-a32-b32.sha256"
cmp scores/scores.tsv "$pub/A31-B31/scores.tsv"
cmp scores/scores.tsv "$tables/scores.tsv"
if [[ $mode != run ]]; then
    sha256sum --quiet -c "$tables/observations.sha256"
    for table in d2/d2-cost.tsv unified/u32-time.tsv unified/u32-deadlines.tsv insertion/s32-insert-time.tsv; do
        cmp "$table" "$tables/${table##*/}"
    done
    bash "$t/u32.sh" "--$mode" "$out/unified" "$root"
    bash "$t/s32_insert.sh" "--$mode" "$out/insertion" "$root"
    bash "$t/s32_separators.sh" "--$mode" "$out/separators" "$root"
    "$PYTHON" -B "$t/u32_support.py" "$out/unified" "$out/insertion" "$work/marginals" >"$work/support.log"
    for k in support bridge; do
        cmp "$work/marginals/u32-$k.tsv" "marginals/u32-$k.tsv"
    done
fi
for k in support bridge; do
    cmp "marginals/u32-$k.tsv" "$tables/u32-$k.tsv"
done
if [[ $mode == audit ]]; then
    "$PYTHON" -B "$t/a19_scores.py" "$tool" "$work/scores" "$root"
    cmp "$work/scores/scores.tsv" scores/scores.tsv
    bash "$t/a32_proof.sh" --check "$out/proof" "$root"
    "$PYTHON" -B "$t/a32_terminal.py" "$out/proof" "$root" --search
    bash "$t/a32_d6.sh" --audit "$out/d6" "$root"
    bash "$t/t32_live.sh" --audit "$out/temporal" "$root"
else
    bash "$t/a32_proof.sh" --ledger "$out/proof" "$root"
    "$PYTHON" -B "$t/a32_terminal.py" "$out/proof" "$root"
    bash "$t/a32_d6.sh" --check "$out/d6" "$root"
    bash "$t/t32_live.sh" --check "$out/temporal" "$root"
fi
bash "$t/t32_fan.sh" --check "$out/temporal" "$root"
bash "$t/a32_d2.sh" --check "$out/d2" "$root"
bash "$t/b32_enrich.sh" --check "$out/enrichment" "$root"
bash "$t/b32_reply.sh" --check "$out/replies" "$root"
bash "$t/b32_distance.sh" --check "$out/distance" "$root"
"$PYTHON" -B "$t/a32_records.py" --check "$root" "$out/proof"
echo 'U32, S32, A32, B32 and T32 archive checks passed'
