#!/usr/bin/env bash
# A23/B23/T23 local research campaign. The archive check never runs an optimizer.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A23-B23
t=$pub/../tests/topology_family
check_run() (
    cd -- "$1"
    sha256sum --quiet -c "$pub/benchmark-a23-b23.sha256" "$tables/d10-distance-pins.sha256"
    (cd proof && sha256sum --quiet -c "$tables/d10-proof.sha256")
    (cd "$pub/.." && sha256sum --quiet -c "$tables/joint-references.sha256")
    (cd "$root" && sha256sum --quiet -c "$tables/joint-sources.sha256" "$tables/d2-sources.sha256")
    (cd d2 && sha256sum --quiet -c "$tables/d2-ledgers.sha256" &&
        cd rectangles && sha256sum --quiet -c "$tables/d2-rectangles.sha256")
    (cd joint && sha256sum --quiet -c "$tables/joint-histograms.sha256" "$tables/joint-tables.sha256")
    (cd d6 && sha256sum --quiet -c "$tables/d6-marked.sha256")
    (cd enrichment
     for group in lock holdout wave adaptive; do
         cmp "$group.sha256" "$tables/b23-$group.sha256"
         sha256sum --quiet -c "$group.sha256"
     done
     cmp pins.tsv "$tables/b23-pins.tsv"
     awk -F '\t' 'NR>1 {print $2 "  " $1}' pins.tsv | sha256sum --quiet -c -)
    bash "$t/a23_forecast.sh" --check "$PWD/forecast" "$root"
    (cd modes && sed -e "s|  code/|  $t/|" -e 's|  proof/|  ../proof/|' -e 's|  forecast/|  ../forecast/|' \
        -e "s|  A22/|  $root/larch3-A22-B22.UlN4aieW/proof/|" \
        -e "s|  A19/|  $root/larch3-A19-B19.eMcgLgLA/repacking/|" seal.sha256 | sha256sum --quiet -c -)
    for file in modes/*.sha256; do
        [[ $file == modes/seal.sha256 ]] || sha256sum --quiet -c "$file"
    done
    bash "$t/t23.sh" --check "$PWD/temporal"
    cmp scores/scores.tsv "$pub/A22-B22/scores.tsv"
    for file in "$tables"/*.tsv; do
        name=${file##*/}
        case "$name" in
            scores.tsv) src=scores/$name ;;
            d10-forecast-*) src=forecast/$name ;;
            d10-modes-acquisition.tsv|d10-modes-new-excluded.tsv) src=modes/${name#d10-modes-} ;;
            d10-modes-*) src=modes/$name ;;
            d10-distance-*) src=distance/$name ;;
            d10-*) src=proof/$name ;;
            d2-work.tsv|b23-meters.tsv)
                [[ $PWD == "$root/larch3-A23-B23.7YViPMG3" ]] || continue
                if [[ $name == d2-* ]]; then src=d2/$name; else src=enrichment/meters.tsv; fi ;;
            d2-rectangles.tsv) src=d2/rectangles/$name ;;
            d2-*) src=d2/$name ;;
            d6-*) src=d6/tables/$name ;;
            joint-*) src=joint/$name ;;
            b23-*) src=enrichment/${name#b23-} ;;
            t23-*) src=reports/$name ;;
            *) echo "unknown table $name" >&2; exit 1 ;;
        esac
        cmp "$src" "$file"
    done
    echo "A23, B23 and T23 archive checks passed"
)
if [[ ${1:-} == --check && $# -le 2 ]]; then
    root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
    check_run "$root/larch3-A23-B23.7YViPMG3"
    exit 0
fi
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 TOOL NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check [RESULTS_ROOT]" >&2
    exit 2
fi
tool=$(realpath -e -- "$1")
root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
export A14_DATA=$root A23_JOINT_TOOL A23_RECT_TOOL
A23_JOINT_TOOL=$(realpath -e -- "${A23_JOINT_TOOL:-$(dirname "$tool")/test_topology_family_joint_prices}")
A23_RECT_TOOL=$(realpath -e -- "${A23_RECT_TOOL:-$(dirname "$tool")/test_topology_family_joint_scores}")
[[ -x $A23_JOINT_TOOL && -x $A23_RECT_TOOL ]]
unset A13_RUN R21_ARCHIVE
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd -- "$pub/.."
sha256sum -- "$tool" "$A23_JOINT_TOOL" "$A23_RECT_TOOL" >"$out/tool.sha256"
python3 -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
cmp "$out/scores/scores.tsv" "$pub/A22-B22/scores.tsv"

# Freeze both parent views and menus before the first child is inspected.
bash "$t/a23_proof.sh" parents "$out/proof" "$root"
bash "$t/a23_forecast.sh" pre "$out/forecast" "$root"
bash "$t/a23_modes.sh" seal "$root" "$out" "$out/modes"
bash "$t/a23_proof.sh" wave "$out/proof" "$root"
for task in control prices extra reserve; do
    bash "$t/a23_forecast.sh" "$task" "$out/forecast" "$root"
done
for task in check aux siblings grade dormant fresh cycles hidden need report; do
    bash "$t/a23_modes.sh" "$task" "$root" "$out" "$out/modes"
done
for task in outer orders priority combine; do
    bash "$t/a23_proof.sh" "$task" "$out/proof" "$root"
done

bash "$t/a23_d2.sh" "$A23_JOINT_TOOL" "$out/d2" "$root"
python3 -B "$t/a23_d2_rectangles.py" "$A23_RECT_TOOL" "$root" "$out/d2" "$out/d2/rectangles"
bash "$t/a23_joint.sh" "$root" "$out/joint"
bash "$t/a23_marked.sh" "$out/d6" "$root"
bash "$t/b23_enrich.sh" "$tool" "$out/enrichment" "$root"
bash "$t/b23_distance.sh" "$out/distance" "$root"
bash "$t/t23.sh" "$root" "$out/temporal" "$out/reports"
bash "$t/t23.sh" --native "$tool" "$out/temporal"
check_run "$out"
