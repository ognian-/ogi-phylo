#!/usr/bin/env bash
# Integrated replay of the A25, B25 and T25 research campaigns.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A25-B25
t=$pub/../tests/topology_family
check_run() (
    cd -- "$1"
    sha256sum --quiet -c "$pub/benchmark-a25-b25.sha256" "$tables/d10-distance-pins.sha256"
    (cd -- "$pub/.." && sha256sum --quiet -c "$tables/d2-references.sha256")
    (cd -- "$root" && sha256sum --quiet -c "$tables/d2-sources.sha256")
    (cd d2 && sha256sum --quiet -c "$tables/d2-histograms.sha256" "$tables/d2-tables.sha256")
    (cd d6 && sha256sum --quiet -c "$tables/d6-marked.sha256")
    (cd suffix && sha256sum --quiet -c "$tables/a25-suffix.sha256" &&
        cd "$t" && sha256sum --quiet -c "$1/suffix/seal.sha256")
    bash "$t/a25_proof.sh" --check "$PWD/proof" "$root"
    bash "$t/b25_enrich.sh" --check "$PWD/enrichment" "$root"
    bash "$t/t25.sh" --check "$PWD/temporal"
    bash "$t/t25_response.sh" check "$root" "$PWD"
    python3 -B "$t/b25_packet.py" - "$root" "$PWD/packets" "$tables" --t25 "$PWD/temporal" --check
    python3 -B "$t/t25_factor.py" check "$root" "$PWD" "$tables"
    cmp scores/scores.tsv "$pub/A24-B24/scores.tsv"
    python3 -B "$t/a25_records.py" --check
    for file in "$tables"/*.tsv; do
        name=${file##*/}
        case "$name" in
            scores.tsv) src=scores/$name ;;
            frontier.tsv) continue ;; # independently resummed above
            a25-suffix.tsv) src=suffix/$name ;;
            d2-*) src=d2/$name ;;
            d6-*) src=d6/$name ;;
            d10-distance-*) src=distance/$name ;;
            d10-modes-*) src=modes/$name ;;
            d10-*) src=proof/$name ;;
            b25-enrich-*|b25-packet-*|t25-*) continue ;; # checked by their own drivers above
            *) echo "unknown table $name" >&2; exit 1 ;;
        esac
        cmp "$src" "$file"
    done
    echo 'A25, B25 and T25 archive checks passed'
)
if [[ ${1:-} == --check && $# -le 2 ]]; then
    root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
    check_run "$root/larch3-A25-B25.utnRMJaI"
    exit 0
fi
if (( $# < 2 || $# > 3 )); then
    echo "usage: $0 TOOL NEW_WORK_DIR [RESULTS_ROOT]" >&2
    echo "       $0 --check [RESULTS_ROOT]" >&2
    exit 2
fi
tool=$(realpath -e -- "$1")
root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
export A14_DATA=$root A25_D2_BUILD
A25_D2_BUILD=$(realpath -e -- "${A25_D2_BUILD:-$(dirname "$tool")}")
export PYTHON=${PYTHON:-python3}
export T25_PYTHON=${T25_PYTHON:-$PYTHON}
"$PYTHON" -B -c 'import numpy'
"$T25_PYTHON" -B -c 'import numpy'
unset A13_RUN R21_ARCHIVE
packets=$A25_D2_BUILD/test_topology_family_packets
[[ -x $tool && -x $packets ]]
for program in joint_chain joint_prices joint_scores; do
    [[ -x $A25_D2_BUILD/test_topology_family_$program ]] || { echo "missing $program" >&2; exit 1; }
done
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd -- "$pub/.."
sha256sum -- "$tool" "$packets" >"$out/tool.sha256"
python3 -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
bash "$t/a25_joint.sh" "$root" "$out/d2"
bash "$t/a25_marked.sh" "$out/d6" "$root"
mkdir "$out/suffix"
(cd "$t" && sha256sum a25_suffix_protocol.txt a25_suffix_source.py) >"$out/suffix/seal.sha256"
if [[ -n ${A25_STRASSEN:-} ]]; then
    python3 -B "$t/a25_suffix_source.py" "$out/suffix" "$root" "$A25_STRASSEN"
else
    cp "$root/larch3-A25-B25.utnRMJaI/suffix/suffix.json" "$out/suffix/"
fi
python3 -B "$t/a25_suffix.py" "$out/suffix"
if [[ ${A25_REFIT:-0} == 1 ]]; then
    for stage in controls base seal prices chain ablate report; do
        PYTHON=${A25_FIT_PYTHON:-$PYTHON} bash "$t/a25_modes.sh" "$stage" "$root" "$out/modes"
    done
else
    bash "$t/a25_modes.sh" replay "$root" "$out/modes"
fi
bash "$t/a25_proof.sh" "$out/proof" "$root"
bash "$t/b25_enrich.sh" "$tool" "$out/enrichment" "$root"
bash "$t/b25_distance.sh" "$out/distance" "$root"
bash "$t/t25.sh" "$root" "$out/temporal" "$out/reports"
T25_ALL=1 bash "$t/t25.sh" --native "$tool" "$out/temporal"
bash "$t/t25_response.sh" run "$root" "$out"
python3 -B "$t/b25_packet.py" "$packets" "$root" "$out/packets" "$out/reports" --t25 "$out/temporal"
"$T25_PYTHON" -B "$t/t25_factor.py" run "$root" "$out" "$out/reports"
for f in "$out/reports/"*.tsv; do cmp "$f" "$tables/${f##*/}"; done
check_run "$out"
