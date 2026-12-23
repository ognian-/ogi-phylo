#!/usr/bin/env bash
# A24/B24/T24 local experiments. --check validates the archived acquisition.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A24-B24
t=$pub/../tests/topology_family
check_run() (
    cd -- "$1"
    sha256sum --quiet -c "$pub/benchmark-a24-b24.sha256" "$tables/d10-distance-pins.sha256"
    bash "$t/a24_proof.sh" --check "$PWD/proof" "$root"
    (cd -- "$pub/.." && sha256sum --quiet -c "$tables/d2-joint-references.sha256")
    (cd -- "$root" && sha256sum --quiet -c "$tables/d2-joint-sources.sha256" "$tables/d2-chart-sources.sha256")
    (cd d2 && sha256sum --quiet -c "$tables/d2-chart.sha256")
    (cd joint && sha256sum --quiet -c "$tables/d2-joint-histograms.sha256" "$tables/d2-joint-tables.sha256")
    (cd d6 && sha256sum --quiet -c "$tables/d6-marked.sha256")
    (cd enrichment
     for name in lock holdout; do
         cmp "$name.sha256" "$tables/b24-$name.sha256"
         sha256sum --quiet -c "$name.sha256"
     done
     cmp pins.tsv "$tables/b24-pins.tsv"
     awk -F '\t' 'NR>1 {print $2 "  " $1}' pins.tsv | sha256sum --quiet -c -)
    (cd modes
     awk -F '\t' 'NR>1 {print $NF "  forecasts/" $1 ".z"}' work.tsv | sha256sum --quiet -c -
     awk -F '\t' 'NR>1 {print $NF "  charges/" $1 ".tsv"}' exact.tsv | sha256sum --quiet -c -
     awk -F '\t' 'NR>1 {print $NF "  inputs/" $1 ".z"}' inputs.tsv | sha256sum --quiet -c -)
    bash "$t/t24.sh" --check "$PWD/temporal"
    cmp scores/scores.tsv "$pub/A23-B23/scores.tsv"
    for file in "$tables"/*.tsv; do
        name=${file##*/}
        case "$name" in
            scores.tsv) src=scores/$name ;;
            d10-forecast-timing.tsv)
                [[ ${A24_REFIT:-0} != 1 ]] || continue
                src=forecast/$name ;;
            d10-forecast-*) src=forecast/$name ;;
            d10-modes-excluded.tsv) src=modes/excluded.tsv ;;
            d10-modes-*) src=modes/$name ;;
            d10-distance-*) src=distance/$name ;;
            d10-*) src=proof/$name ;;
            b24-meters.tsv)
                [[ $PWD == "$root/larch3-A24-B24.zSsgzIxi" ]] || continue
                src=enrichment/meters.tsv ;;
            d2-chart-*) src=d2/$name ;;
            d2-joint-*) src=joint/$name ;;
            d6-*) src=d6/tables/$name ;;
            b24-*) src=enrichment/${name#b24-} ;;
            t24-*) src=reports/$name ;;
            *) echo "unknown table $name" >&2; exit 1 ;;
        esac
        cmp "$src" "$file"
    done
    echo "A24, B24 and T24 archive checks passed"
)
if [[ ${1:-} == --check && $# -le 2 ]]; then
    root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
    check_run "$root/larch3-A24-B24.zSsgzIxi"
    exit 0
fi
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 TOOL NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check [RESULTS_ROOT]" >&2
    exit 2
fi
tool=$(realpath -e -- "$1")
root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
export A14_DATA=$root A24_JOINT_TOOL A24_CHAIN_TOOL
A24_JOINT_TOOL=$(realpath -e -- "${A24_JOINT_TOOL:-$(dirname "$tool")/test_topology_family_joint_prices}")
A24_CHAIN_TOOL=$(realpath -e -- "${A24_CHAIN_TOOL:-$(dirname "$tool")/test_topology_family_joint_chain}")
[[ -x $A24_JOINT_TOOL && -x $A24_CHAIN_TOOL ]]
# T24 acquires its original cohort with this tool before replaying with TOOL.
cohort=$root/larch3-A23-B23.7YViPMG3/integration/larch3
if [[ ! -x $cohort ]]; then
    echo "Missing executable for T24 acquisition at $cohort" >&2
    exit 1
fi
printf '%s  %s\n' 3b52cdfbfa4010b24332b7c12dcfd56b17521935bb4b039b17fe0b48a50df0c9 "$cohort" |
    sha256sum --quiet -c -
"${PYTHON:-python3}" -B -c 'import numpy'
unset A13_RUN R21_ARCHIVE
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd -- "$pub/.."
sha256sum -- "$tool" "$A24_JOINT_TOOL" "$A24_CHAIN_TOOL" >"$out/tool.sha256"
python3 -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
for stage in inputs seal check exact prices report compact; do
    bash "$t/a24_modes.sh" "$stage" "$root" "$out/modes"
done
bash "$t/a24_forecast.sh" "$out/forecast" "$root"
bash "$t/a24_proof.sh" "$out/proof" "$root"
bash "$t/a24_d2.sh" "$A24_CHAIN_TOOL" "$out/d2" "$root"
bash "$t/a24_joint.sh" "$root" "$out/joint"
bash "$t/a24_marked.sh" "$out/d6" "$root"
bash "$t/b24_enrich.sh" "$tool" "$out/enrichment" "$root"
bash "$t/b24_distance.sh" "$out/distance" "$root"
bash "$t/t24.sh" "$root" "$out/temporal" "$out/reports"
bash "$t/t24.sh" --native "$tool" "$out/temporal"
check_run "$out"
