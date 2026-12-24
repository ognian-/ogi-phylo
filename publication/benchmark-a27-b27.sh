#!/usr/bin/env bash
# Standalone research acquisition and independent archive checks.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A27-B27
t=$pub/../tests/topology_family
export PYTHON=${PYTHON:-python3}
export T27_PYTHON=${T27_PYTHON:-$PYTHON}
export T27_WORKERS=${T27_WORKERS:-1}
unset A13_RUN R21_ARCHIVE

check_run() (
    cd -- "$1"
    "$PYTHON" -B -c 'import numpy'
    sha256sum --quiet -c "$pub/benchmark-a27-b27.sha256"
    (cd -- "$pub/.." && sha256sum --quiet -c "$tables/d2-references.sha256" "$tables/methods.sha256")
    (cd -- "$root" && sha256sum --quiet -c "$tables/d2-sources.sha256")
    (cd d2 && sha256sum --quiet -c "$tables/d2-histograms.sha256" "$tables/d2-tables.sha256")
    (cd d6 && sha256sum --quiet -c "$tables/d6-marked.sha256")
    (cd modes
        cmp seal.sha256 "$tables/d10-modes-seal.sha256"
        cmp report.sha256 "$tables/d10-modes-report.sha256"
        sha256sum --quiet -c "$tables/d10-modes-holdout.sha256" report.sha256
        cd follow
        cmp follow.sha256 "$tables/d10-modes-follow.sha256"
        sha256sum --quiet -c follow.sha256)
    bash "$t/a27_proof.sh" --check "$PWD" "$root"
    bash "$t/b27_enrich.sh" --check "$PWD/enrichment" "$root"
    bash "$t/b27_distance.sh" --check "$PWD/distance"
    bash "$t/t27.sh" --check "$PWD/temporal" "$root"
    bash "$t/b27_block.sh" --check "$root" "$PWD/temporal" "$PWD/packets" "$tables"
    bash "$t/t27_response.sh" check "$root" "$PWD" "$tables"
    python3 -B "$t/t27_response_confirm.py" check "$root" "$PWD" "$tables"
    python3 -B "$t/t27_response_boundary.py" check "$root" "$PWD" "$tables"
    "$PYTHON" -B "$t/a27_cover_check.py"
    python3 -B "$t/a27_records.py" --check
    cmp scores/scores.tsv "$pub/A26-B26/scores.tsv"
    for file in "$tables"/*.tsv; do
        name=${file##*/}
        case "$name" in
            scores.tsv) src=scores/$name ;;
            frontier.tsv) continue ;; # independently summed above
            d2-plan.tsv) continue ;; # input pinned by d2-references.sha256
            d2-*) src=d2/$name ;;
            d6-*) src=d6/$name ;;
            d10-distance-*) src=distance/$name ;;
            d10-modes-follow*) src=modes/follow/$name ;;
            d10-modes-*) src=modes/$name ;;
            d10-targets.tsv|d10-tails.tsv|d10-block-events.tsv|d10-soft.tsv) src=moment/$name ;;
            d10-*) src=proof/$name ;;
            b27-enrich-*|b27-block-*|t27-*) continue ;; # checked by their own drivers above
            *) echo "unknown table $name" >&2; exit 1 ;;
        esac
        cmp "$src" "$file"
    done
    echo 'A27, B27 and T27 archive checks passed'
)
if [[ ${1:-} == --check && $# -le 2 ]]; then
    root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
    check_run "$root/larch3-A27-B27.vrbzyRru"
    exit 0
fi
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 TOOL NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check [RESULTS_ROOT]" >&2
    exit 2
fi
tool=$(realpath -e -- "$1")
root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
export A14_DATA=$root A27_D2_BUILD
A27_D2_BUILD=$(realpath -e -- "${A27_D2_BUILD:-$(dirname "$tool")}")
export A27_FIT_PYTHON=${A27_FIT_PYTHON:-$PYTHON}
"$PYTHON" -B -c 'import numpy'
"$T27_PYTHON" -B -c 'import numpy'
mode=replay
follow=--check
if [[ ${A27_REFIT:-0} == 1 ]]; then
    mode=refit
    follow=--fit
    "$A27_FIT_PYTHON" -B -c 'import scipy.optimize, numpy'
fi
command -v zstd >/dev/null
for program in joint_chain joint_prices; do
    [[ -x $A27_D2_BUILD/test_topology_family_$program ]] || { echo "missing $program" >&2; exit 1; }
done
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd -- "$pub/.."
sha256sum -- "$tool" >"$out/tool.sha256"
python3 -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
bash "$t/a27_joint.sh" "$root" "$out/d2"
bash "$t/a27_marked.sh" "$out/d6" "$root"
PYTHON=$A27_FIT_PYTHON bash "$t/a27_modes.sh" "$mode" "$root" "$out/modes"
PYTHON=$A27_FIT_PYTHON bash "$t/a27_modes.sh" holdout "$root" "$out/modes"
PYTHON=$A27_FIT_PYTHON bash "$t/a27_modes_follow.sh" "$follow" "$root" "$out/modes/follow"
bash "$t/a27_proof.sh" "$out" "$root"
bash "$t/b27_enrich.sh" "$tool" "$out/enrichment" "$root"
bash "$t/b27_distance.sh" "$out/distance" "$root"
mkdir "$out/reports"
bash "$t/t27.sh" --open "$root" "$out/temporal"
bash "$t/b27_block.sh" --freeze "$root" "$out/temporal" "$out/packets"
bash "$t/t27_response.sh" freeze "$root" "$out" "$out/reports"
(cd "$out" && sha256sum --quiet -c "$tables/t27-prospective.sha256")
bash "$t/t27.sh" --continue "$root" "$out/temporal" "$out/reports" \
    "$out/packets/frozen/freeze.sha256" "$out/response/forecast.sha256"
bash "$t/t27.sh" --native "$tool" "$out/temporal"
bash "$t/b27_block.sh" --continue "$root" "$out/temporal" "$out/packets" "$out/reports"
bash "$t/t27_response.sh" run "$root" "$out" "$out/reports"
python3 -B "$t/t27_response_confirm.py" run "$root" "$out" "$out/reports"
python3 -B "$t/t27_response_boundary.py" run "$root" "$out" "$out/reports"
for f in "$out/reports/"*.tsv; do cmp "$f" "$tables/${f##*/}"; done
check_run "$out"
