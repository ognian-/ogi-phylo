#!/usr/bin/env bash
# Run the staged research campaign in a fresh directory, or check the archive.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A21-B21
t=$pub/../tests/topology_family
check_run() (
    cd -- "$1"
    sha256sum --quiet -c "$pub/benchmark-a21-b21.sha256" "$tables/d10-distance-pins.sha256" \
        "$tables/d10-modes-results.sha256" "$tables/d10-modes-reserve.sha256"
    (cd proof && sha256sum --quiet -c "$tables/d10-proof.sha256")
    (cd d2 && sha256sum --quiet -c "$tables/d2-ledgers.sha256")
    (cd "$pub/.." && sha256sum --quiet -c "$tables/joint-references.sha256")
    (cd "$root" && sha256sum --quiet -c "$tables/joint-sources.sha256" "$tables/d6-inputs.sha256")
    (cd joint && sha256sum --quiet -c "$tables/joint-histograms.sha256" "$tables/joint-tables.sha256")
    (cd d6 && sha256sum --quiet -c "$tables/d6-marked.sha256")
    (cd enrichment
     for group in full wave test; do
         cmp "$group-pins.tsv" "$tables/b21-$group-pins.tsv"
         awk -F '\t' 'NR>1 {print $2 "  " $1}' "$group-pins.tsv" | sha256sum --quiet -c -
     done)
    bash "$t/a21_forecast.sh" --check --after "$PWD/forecast" "$root"
    cmp modes/seal.sha256 "$tables/d10-modes-seal.sha256"
    (cd modes && sed -e "s|  code/|  $t/|" -e 's|  proof/|  ../proof/|' \
        -e "s|  A20/|  $root/larch3-A20-B20.Y4qyDlQF/proof/|" seal.sha256 | sha256sum --quiet -c -)
    bash "$t/t21.sh" --check "$PWD/temporal"
    cmp scores/scores.tsv "$pub/A20-B20/scores.tsv"
    echo "A21, B21 and T21 archive checks passed"
)
if [[ ${1:-} == --check && $# -le 2 ]]; then
    root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
    check_run "$root/larch3-A21-B21.zMYXFzug"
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
cmp "$out/scores/scores.tsv" "$pub/A20-B20/scores.tsv"

# Seal the parent orders before the queue produces any child outcomes.
bash "$t/a21_proof.sh" parents "$out/proof" "$root"
bash "$t/a21_modes.sh" seal "$root" "$out" "$out/modes"
bash "$t/a21_proof.sh" wave "$out/proof" "$root"
bash "$t/a21_forecast.sh" "$out/forecast" "$root"
bash "$t/a21_modes.sh" grade "$root" "$out" "$out/modes"
bash "$t/a21_forecast.sh" --after "$out/forecast" "$root"
for task in reserve cost paid mix; do
    bash "$t/a21_modes.sh" "$task" "$root" "$out" "$out/modes"
done
bash "$t/a21_proof.sh" prices "$out/proof" "$root"

bash "$t/a21_d2.sh" "$tool" "$out/d2" "$root"
python3 -B "$t/a21_d2_report.py" "$out/d2" "$out/reports" "$root"
for item in comparison cover junctions policies traces upper; do
    cmp "$out/reports/d2-$item.tsv" "$tables/d2-$item.tsv"
done
bash "$t/a21_joint.sh" "$root" "$out/joint"
bash "$t/a21_marked.sh" "$out/d6" "$root"

bash "$t/b21_enrich.sh" "$tool" "$out/enrichment" "$root"
bash "$t/b21_distance.sh" "$out/distance" "$root"
bash "$t/t21.sh" "$root" "$out/temporal" "$out/reports" "$out/enrichment"
bash "$t/t21.sh" --native "$tool" "$out/temporal"
check_run "$out"
