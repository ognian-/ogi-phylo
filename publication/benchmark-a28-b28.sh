#!/usr/bin/env bash
# A28, B28 and T28 research acquisition and read-only archive verification.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A28-B28
t=$pub/../tests/topology_family
export PYTHON=${PYTHON:-python3}
export A28_FIT_PYTHON=${A28_FIT_PYTHON:-$PYTHON}
export T28_WORKERS=${T28_WORKERS:-1} T28_LIVE_WORKERS=${T28_LIVE_WORKERS:-1}
for name in PYTHON A28_FIT_PYTHON; do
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
        out=$root/larch3-A28-B28.6yV6R34x
        tool=$root/larch3-A23-B23.7YViPMG3/integration/larch3 ;;
    --*) usage ;;
    *) (( $#>=2 && $#<=3 )) || usage
        root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
        tool=$(realpath -e -- "$1") ;;
esac
"$PYTHON" -B -c 'import numpy'
[[ $T28_WORKERS =~ ^[12]$ && $T28_LIVE_WORKERS =~ ^[12]$ && ${A28_WORKERS:-3} =~ ^[1-9][0-9]*$ ]] ||
    { echo "Use one or two temporal workers and a positive A28_WORKERS." >&2; exit 2; }
(cd -- "$pub/.." && sha256sum --quiet -c "$tables/methods.sha256")
(cd -- "$tables" && sha256sum --quiet -c tables.sha256)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
if [[ $mode == run ]]; then
    command -v zstd >/dev/null
    export A28_D2_BUILD
    A28_D2_BUILD=$(realpath -e -- "${A28_D2_BUILD:-$(dirname "$tool")}")
    for program in joint_chain joint_prices; do
        [[ -x $A28_D2_BUILD/test_topology_family_$program ]] || { echo "missing $program" >&2; exit 1; }
    done
    if [[ ${A28_REFIT:-0} == 1 ]]; then
        "$A28_FIT_PYTHON" -B -c 'import numpy, scipy.optimize, highspy'
    fi
    cmp "$tool" "$root/larch3-A23-B23.7YViPMG3/integration/larch3"
    mkdir -- "$2"
    out=$(realpath -e -- "$2")
    cd -- "$pub/.."
    sha256sum -- "$tool" > "$out/tool.sha256"
    python3 -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
    cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
    bash "$t/a28_proof.sh" "$out/proof" "$root"
    bash "$t/a28_cuts.sh" "$out/cuts" "$root"
    bash "$t/a28_d2.sh" "$out/d2" "$root"
    bash "$t/a28_d6.sh" "$out/d6" "$root"
    bash "$t/b28_enrich.sh" "$tool" "$out/enrichment" "$root"
    bash "$t/b28_reply.sh" "$out/replies" "$root"
    bash "$t/b28_distance.sh" "$out/distance" "$root"
    bash "$t/t28_founders.sh" "$tool" "$out/temporal" "$root"
    bash "$t/t28_live.sh" "$out/live" "$root"
    "$PYTHON" -B "$t/t28_live_release.py" "$out/live" "$root"
    mkdir "$out/forecasts"
    "$PYTHON" -B "$t/t28_forecast_panel.py" "$out/live" "$out/forecasts"
    "$PYTHON" -B "$t/t28_exchange.py" "$out" "$root"
fi
cd -- "$out"
sha256sum --quiet -c "$pub/benchmark-a28-b28.sha256"
cmp scores/scores.tsv "$pub/A27-B27/scores.tsv"
cmp scores/scores.tsv "$tables/scores.tsv"
if [[ $mode != run ]]; then
    sha256sum --quiet -c "$tables/observations.sha256"
    (cd proof && sha256sum --quiet -c "$tables/d10-price.sha256")
    (cd temporal/independent && sha256sum --quiet -c "$tables/t28-founder-independent.sha256")
    for f in d2/d2-cost.tsv proof/d10-price-{cost,match}.tsv; do cmp "$f" "$tables/${f##*/}"; done
else
    # Fresh runs have their own timing observations and timing-matched subsets.
    cut -f1-3 d2/d2-cost.tsv > "$work/charges"
    cut -f1-3 "$tables/d2-cost.tsv" | cmp - "$work/charges"
fi
bash "$t/a28_d2.sh" --check "$out/d2" "$root"
(cd d6 && sha256sum --quiet -c "$tables/d6-marked.sha256")
for f in "$tables"/d6-*.tsv; do cmp "$f" "d6/${f##*/}"; done
if [[ $mode == audit ]]; then
    python3 -B "$t/a19_scores.py" "$tool" "$work/scores" "$root"
    cmp "$work/scores/scores.tsv" scores/scores.tsv
    bash "$t/a28_d6.sh" --check "$out/d6" "$root"
    bash "$t/a28_proof.sh" --check "$out/proof" "$root"
    bash "$t/a28_cuts.sh" --audit "$out/cuts" "$root"
else
    python3 -B "$t/a28_price_report.py" "$out/proof" "$root" --check
    python3 -B "$t/a28_tail_literal.py"
    bash "$t/a28_cuts.sh" --check "$out/cuts" "$root"
fi
python3 -B "$t/a28_ledger_test.py" "$out" "$root"
for name in stages screen; do cmp "proof/d10-price-$name.tsv" "$tables/d10-price-$name.tsv"; done
bash "$t/b28_enrich.sh" --check "$out/enrichment" "$root"
bash "$t/b28_reply.sh" --check "$out/replies" "$root"
bash "$t/b28_distance.sh" --check "$out/distance" "$root"
bash "$t/t28_founders.sh" --check "$out/temporal" "$root"
bash "$t/t28_live.sh" --check "$out/live" "$root"
"$PYTHON" -B "$t/t28_live_release.py" --check "$out/live" "$root"
"$PYTHON" -B "$t/t28_exchange.py" "$out" "$root" --check
"$PYTHON" -B "$t/t28_forecast_check.py"
"$PYTHON" -B "$t/t28_forecast_panel.py" "$out/live" "$work"
cmp "$work/t28-forecast-comparison.tsv" "$tables/t28-forecast-comparison.tsv"
cmp "$work/t28-forecast-comparison.tsv" forecasts/t28-forecast-comparison.tsv
if [[ $mode == audit ]]; then
    "$PYTHON" -B "$t/t28_founder_replay.py" "$tool" "$out/temporal" "$root" "$work/normalized.tsv" \
        --workers "$T28_WORKERS"
    cmp "$work/normalized.tsv" "$tables/t28-founder-normalized.tsv"
    bash "$t/t28_live.sh" --audit "$out/live" "$root"
    "$PYTHON" -B "$t/t28_live_release.py" --audit "$out/live" "$root"
    "$PYTHON" -B "$t/t28_live_native.py" "$out/live" "$root"
fi
python3 -B "$t/a28_records.py" --check
echo 'A28, B28 and T28 archive checks passed'
