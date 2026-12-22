#!/usr/bin/env bash
# Staged campaign. Use new output directories only.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A20-B20
t=$pub/../tests/topology_family
check_run() (
    cd -- "$1"
    sha256sum --quiet -c "$pub/benchmark-a20-b20.sha256" "$tables/d10-distance-pins.sha256"
    (cd proof && sha256sum --quiet -c "$tables/d10-proof.sha256")
    (cd partitions && sha256sum --quiet -c "$tables/chai-check.sha256" artifacts.sha256)
    (cd d2 && sha256sum --quiet -c "$tables/d2-ledgers.sha256")
    (cd d6 && sha256sum --quiet -c "$tables/d6-fourth.sha256")
    (cd enrichment && awk -F '\t' 'NR>1 {print $2 "  " $1}' "$tables/b20-pins.tsv" | sha256sum --quiet -c -)
    bash "$t/a20_forecast.sh" --check "$PWD/forecast" "$root" "$PWD/proof"
    bash "$t/t20.sh" --check "$PWD/temporal"
    (cd modes && sed -e "s|  code/|  $t/|" -e 's|  temporal/|  ../temporal/|' "$tables/t20-modes.sha256" |
        sha256sum --quiet -c -)
    cmp "$PWD/scores/scores.tsv" "$pub/A19-B19/scores.tsv"
    echo "A20, B20 and T20 archive checks passed"
)
if [[ ${1:-} == --check && $# -le 2 ]]; then
    root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
    check_run "$root/larch3-A20-B20.Y4qyDlQF"
    exit 0
fi
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 TOOL NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check [RESULTS_ROOT]" >&2
    exit 2
fi
tool=$(realpath -e -- "$1")
root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
export A14_DATA=$root
unset A13_RUN R21_ARCHIVE
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd -- "$pub/.."
sha256sum -- "$tool" >"$out/tool.sha256"

python3 -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
cmp "$out/scores/scores.tsv" "$pub/A19-B19/scores.tsv"

# Seal the menus ahead of their held outcomes. Refit LP proposals only on request.
bash "$t/a20_forecast.sh" --lock "$out/forecast" "$root"
bash "$t/a20_proof.sh" wave "$out/proof" "$root"
bash "$t/a20_forecast.sh" --finish "$out/forecast" "$root" "$out/proof"
bash "$t/a20_chai.sh" "$tool" "$out/partitions" "$root" "$out/proof/leaves-8.tsv"
bash "$t/a20_proof.sh" prices "$out/proof" "$root"

bash "$t/a20_d2.sh" "$tool" "$out/d2" "$root"
python3 -B "$t/a20_d2_report.py" "$out/d2" "$out/reports" "$root"
for item in upper ablations ranks traces schedules cover low once-winners; do
    cmp "$out/reports/d2-$item.tsv" "$tables/d2-$item.tsv"
done
bash "$t/a20_marked.sh" "$tool" "$out/d6"
bash "$t/b20_enrich.sh" "$tool" "$out/enrichment" "$root"
bash "$t/b20_distance.sh" "$out/distance" "$root"
bash "$t/t20.sh" "$tool" "$root" "$out/temporal" "$out/reports" -
bash "$t/t20.sh" --native "$tool" "$out/temporal"
check_run "$out"
