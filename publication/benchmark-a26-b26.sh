#!/usr/bin/env bash
# Standalone research acquisition and independent archive checks.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A26-B26
t=$pub/../tests/topology_family
export PYTHON=${PYTHON:-python3}
export T26_PYTHON=${T26_PYTHON:-$PYTHON}
export T26_WORKERS=${T26_WORKERS:-1}
unset A13_RUN R21_ARCHIVE

check_run() (
    cd -- "$1"
    "$PYTHON" -B -c 'import numpy'
    sha256sum --quiet -c "$pub/benchmark-a26-b26.sha256"
    (cd -- "$pub/.." && sha256sum --quiet -c "$tables/d2-references.sha256" "$tables/methods.sha256")
    (cd -- "$root" && sha256sum --quiet -c "$tables/d2-sources.sha256")
    (cd d2 && sha256sum --quiet -c "$tables/d2-histograms.sha256" "$tables/d2-tables.sha256")
    (cd d6 && sha256sum --quiet -c "$tables/d6-marked.sha256")
    (cd modes && sha256sum --quiet -c "$tables/d10-modes-dormant.sha256")
    (cd confirmation && cmp t26-confirmation.sha256 "$tables/t26-confirmation.sha256" &&
        sha256sum --quiet -c "$tables/t26-confirmation.sha256" archive.sha256)
    bash "$t/a26_proof.sh" --check "$PWD/proof" "$root"
    bash "$t/b26_enrich.sh" --check "$PWD/enrichment" "$root"
    bash "$t/b26_distance.sh" --check "$PWD/distance"
    bash "$t/t26.sh" --check "$PWD/temporal"
    bash "$t/b26_block.sh" --check "$root" "$PWD/temporal" "$PWD/packets" "$tables"
    "$PYTHON" -B "$t/t26_factor_lead.py" "$root" "$PWD" "$tables" --check
    bash "$t/t26_response.sh" check "$root" "$PWD" "$tables"
    python3 -B "$t/t26_confirmation.py" check "$root" "$PWD/confirmation" \
        "$PWD/response/confirmation/forecast.sha256"
    python3 -B "$t/t26_response_confirm.py" check "$root" "$PWD" "$tables"
    python3 -B "$t/a26_guards.py"
    "$PYTHON" -B "$t/a26_cover_check.py"
    python3 -B "$t/a26_records.py" --check
    cmp scores/scores.tsv "$pub/A25-B25/scores.tsv"
    for file in "$tables"/*.tsv; do
        name=${file##*/}
        case "$name" in
            scores.tsv) src=scores/$name ;;
            frontier.tsv) continue ;; # independently summed above
            d2-*) src=d2/$name ;;
            d6-*) src=d6/$name ;;
            d10-distance-*) src=distance/$name ;;
            d10-modes-*) src=modes/$name ;;
            d10-*) src=proof/$name ;;
            t26-depth.tsv)
                tmp=$(mktemp -d)
                trap 'rm -f -- "$tmp/depth.tsv"; rmdir -- "$tmp"' EXIT
                python3 -B "$t/t26_depth.py" "$root" "$PWD/temporal" "$tmp/depth.tsv"
                src=$tmp/depth.tsv ;;
            b26-enrich-*|b26-block-*|t26-*) continue ;; # checked by their own drivers above
            *) echo "unknown table $name" >&2; exit 1 ;;
        esac
        cmp "$src" "$file"
    done
    echo 'A26, B26 and T26 archive checks passed'
)
if [[ ${1:-} == --check && $# -le 2 ]]; then
    root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
    check_run "$root/larch3-A26-B26.aSa3Lwr5"
    exit 0
fi
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 TOOL NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check [RESULTS_ROOT]" >&2
    exit 2
fi
tool=$(realpath -e -- "$1")
root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
export A14_DATA=$root A26_D2_BUILD
A26_D2_BUILD=$(realpath -e -- "${A26_D2_BUILD:-$(dirname "$tool")}")
export A26_FIT_PYTHON=${A26_FIT_PYTHON:-$PYTHON}
"$PYTHON" -B -c 'import numpy'
"$T26_PYTHON" -B -c 'import numpy'
mode=replay
if [[ ${A26_REFIT:-0} == 1 ]]; then
    mode=refit
    "$A26_FIT_PYTHON" -B -c 'import scipy.optimize, numpy'
fi
command -v zstd >/dev/null
for program in joint_chain joint_prices; do
    [[ -x $A26_D2_BUILD/test_topology_family_$program ]] || { echo "missing $program" >&2; exit 1; }
done
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd -- "$pub/.."
sha256sum -- "$tool" >"$out/tool.sha256"
python3 -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
bash "$t/a26_joint.sh" "$root" "$out/d2"
bash "$t/a26_marked.sh" "$out/d6" "$root"
PYTHON=$A26_FIT_PYTHON bash "$t/a26_modes.sh" "$mode" "$root" "$out/modes"
PYTHON=$A26_FIT_PYTHON bash "$t/a26_modes.sh" dormant "$root" "$out/modes"
bash "$t/a26_proof.sh" "$out/proof" "$root"
bash "$t/b26_enrich.sh" "$tool" "$out/enrichment" "$root"
bash "$t/b26_distance.sh" "$out/distance" "$root"
mkdir "$out/reports"
bash "$t/t26.sh" --open "$root" "$out/temporal"
bash "$t/b26_block.sh" --freeze "$root" "$out/temporal" "$out/packets"
bash "$t/t26_response.sh" freeze "$root" "$out" "$out/reports"
(cd "$out" && sha256sum --quiet -c "$tables/t26-prospective.sha256")
bash "$t/t26.sh" --continue "$root" "$out/temporal" "$out/reports" \
    "$out/packets/frozen/freeze.sha256" "$out/response/forecast.sha256"
bash "$t/t26.sh" --native "$tool" "$out/temporal"
bash "$t/b26_block.sh" --continue "$root" "$out/temporal" "$out/packets" "$out/reports"
"$PYTHON" -B "$t/t26_factor_lead.py" "$root" "$out" "$out/reports"
bash "$t/t26_response.sh" run "$root" "$out" "$out/reports"
python3 -B "$t/t26_confirmation.py" open "$root" "$out/confirmation" --workers "$T26_WORKERS"
python3 -B "$t/t26_response_confirm.py" freeze "$root" "$out" "$out/reports"
python3 -B "$t/t26_confirmation.py" continue "$root" "$out/confirmation" \
    "$out/response/confirmation/forecast.sha256" --workers "$T26_WORKERS"
python3 -B "$t/t26_response_confirm.py" run "$root" "$out" "$out/reports"
for f in "$out/reports/"*.tsv; do cmp "$f" "$tables/${f##*/}"; done
check_run "$out"
