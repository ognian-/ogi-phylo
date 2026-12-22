#!/usr/bin/env bash
# Run the staged research campaign in a fresh directory, or check the archive.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A22-B22
t=$pub/../tests/topology_family
check_run() (
    cd -- "$1"
    sha256sum --quiet -c "$pub/benchmark-a22-b22.sha256" "$tables/d10-distance-pins.sha256"
    (cd proof && sha256sum --quiet -c "$tables/d10-proof.sha256")
    (cd "$pub/.." && sha256sum --quiet -c "$tables/joint-references.sha256")
    (cd "$root" && sha256sum --quiet -c "$tables/joint-sources.sha256" "$tables/d2-sources.sha256")
    (cd d2 && sha256sum --quiet -c "$tables/d2-ledgers.sha256")
    (cd joint && sha256sum --quiet -c "$tables/joint-histograms.sha256" "$tables/joint-tables.sha256")
    (cd d6 && sha256sum --quiet -c "$tables/d6-marked.sha256")
    (cd enrichment
     cmp lock.sha256 "$tables/b22-lock.sha256"
     sha256sum --quiet -c lock.sha256
     for group in '' 'switch/'; do
         cmp "${group}pins.tsv" "$tables/b22-${group:+switch-}pins.tsv"
         (cd "./$group" && awk -F '\t' 'NR>1 {print $2 "  " $1}' pins.tsv | sha256sum --quiet -c -)
     done)
    bash "$t/a22_forecast.sh" --check-bank "$PWD/forecast" "$root"
    cmp modes/seal.sha256 "$tables/d10-modes-seal.sha256"
    (cd modes && sed -e "s|  code/|  $t/|" -e 's|  proof/|  ../proof/|' \
        -e "s|  A21/|  $root/larch3-A21-B21.zMYXFzug/proof/|" seal.sha256 | sha256sum --quiet -c -)
    for task in matched results paired frontier calibration readout drop; do
        cmp "modes/$task.sha256" "$tables/d10-modes-$task.sha256"
        sha256sum --quiet -c "modes/$task.sha256"
    done
    bash "$t/t22.sh" --check "$PWD/temporal"
    cmp scores/scores.tsv "$pub/A21-B21/scores.tsv"
    # Check that the published tables agree with the authenticated archive.
    # Timing ledgers vary across machines, so only check them on the original run.
    for file in "$tables"/*.tsv; do
        name=${file##*/}
        case "$name" in
            scores.tsv) src=scores/$name ;;
            d10-forecast-*) src=forecast/$name ;;
            d10-modes-work.tsv) src=modes/work.tsv ;;
            d10-modes-*) src=modes/$name ;;
            d10-distance-*) src=distance/$name ;;
            d10-*) src=proof/$name ;;
            d2-work.tsv|b22-meters.tsv)
                [[ $PWD == "$root/larch3-A22-B22.UlN4aieW" ]] || continue
                if [[ $name == d2-* ]]; then src=d2/$name; else src=enrichment/meters.tsv; fi ;;
            d2-*) src=d2/$name ;;
            d6-*) src=d6/tables/$name ;;
            joint-*) src=joint/$name ;;
            b22-switch-*) src=enrichment/switch/${name#b22-switch-} ;;
            b22-broad-activation.tsv) src=enrichment/B/activation.tsv ;;
            b22-*) src=enrichment/${name#b22-} ;;
            t22-*) src=reports/$name ;;
            *) echo "unknown table $name" >&2; exit 1 ;;
        esac
        cmp "$src" "$file"
    done
    echo "A22, B22 and T22 archive checks passed"
)
if [[ ${1:-} == --check && $# -le 2 ]]; then
    root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
    check_run "$root/larch3-A22-B22.UlN4aieW"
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
export A22_JOINT_TOOL
A22_JOINT_TOOL=$(realpath -e -- "${A22_JOINT_TOOL:-$(dirname "$tool")/test_topology_family_joint_scores}")
[[ -x $A22_JOINT_TOOL ]]
unset A13_RUN R21_ARCHIVE
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd -- "$pub/.."
sha256sum -- "$tool" "$A22_JOINT_TOOL" >"$out/tool.sha256"
python3 -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
cmp "$out/scores/scores.tsv" "$pub/A21-B21/scores.tsv"

# Seal the parent orders before the queue produces any child outcomes.
bash "$t/a22_proof.sh" parents "$out/proof" "$root"
bash "$t/a22_modes.sh" seal "$root" "$out" "$out/modes"
bash "$t/a22_proof.sh" wave "$out/proof" "$root"
bash "$t/a22_forecast.sh" control "$out/forecast" "$root"
for task in matched grade; do
    bash "$t/a22_modes.sh" "$task" "$root" "$out" "$out/modes"
done
for task in prices bank; do
    bash "$t/a22_forecast.sh" "$task" "$out/forecast" "$root"
done
for task in paired frontier calibrate paid drop; do
    bash "$t/a22_modes.sh" "$task" "$root" "$out" "$out/modes"
done
for task in orders combine; do
    bash "$t/a22_proof.sh" "$task" "$out/proof" "$root"
done

bash "$t/a22_d2.sh" "$A22_JOINT_TOOL" "$out/d2" "$root"
bash "$t/a22_joint.sh" "$root" "$out/joint"
bash "$t/a22_marked.sh" "$out/d6" "$root"
bash "$t/b22_enrich.sh" "$tool" "$out/enrichment" "$root"
bash "$t/b22_distance.sh" "$out/distance" "$root"
bash "$t/t22.sh" "$root" "$out/temporal" "$out/reports"
bash "$t/t22.sh" --native "$tool" "$out/temporal"
check_run "$out"
