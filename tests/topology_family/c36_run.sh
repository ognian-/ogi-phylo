#!/usr/bin/env bash
# Native acquisitions and independently executable replay components.
# Run through publication/benchmark-a36-b36.sh for the sealed study.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE U34_ROWS U34_CATALOG
t=$(dirname "$(realpath "$0")")
cmd=$1 data=$2 raw=$3 large=$4 work=$5 tool=$6
last=$data/larch3-A35-B35.uaa3dHT0
pub=$t/../../publication/A35-B35
e=$large/enrichment r=$large/replies z=$large/distance h=$large/temporal
u=$raw/unified o=$raw/obstructions
py() { "${PYTHON:-python3}" -B "$t/$1.py" "${@:2}"; }
native() { "${CXX:-g++}" -std=c++20 -O3 -march=native "${@:3}" "$t/$1.cpp" -o "$2"; }
symbolic() {
    py s36_orbit_trials "$raw/symbolic"
    py s36_context "$raw/symbolic"
    py s36_separator_trials "$raw/symbolic"
}
small() {
    mkdir -p "$o"
    native u35_census "$work/batch" -I"$work/walk"
    py u36_census "$work/batch" "$o"
    py u36_cell_check "$work/walk" "$o"
    native u36_files "$work/files" -Wall -Wextra -Werror
    py u36_file_audit "$o"
    py u36_files "$o" "$work/files"
    native u36_probes "$work/probes" -Wall -Wextra -Werror
    py u36_probes | "$work/probes" >"$o/bytes.txt"
    py u36_probes "$o/bytes.txt" "$o"
    py b36_fixture >"$o/fixture.txt"
}
walk() {
    py u36_inputs "$data" "$u"
    py u36_build "$work/walk" "$data" "$u"
    for g in real donor random;do
        py u31_oracle "$work/walk/centroid" "$u/$g"
        py u36_walk "$work/walk" "$u" "$g"
        py u36_grade "$data" "$u" "$work/walk" "$g"
    done
    py u36_grade "$data" "$u" "$work/walk" summary
    py u36_steer "$u" "$u"
    small
    for k in 18 54;do py u36_shrink "$work/walk" "$data" "$o" "$k";done
    for k in old 10 11 12;do py u36_cross "$work/walk" "$data" "$u" "$o" "$k";done
    py u36_bills "$u" "$o"
}
proof() {
    py a36_campaign "$raw/proof" "$data" "$1"
    py a36_words "$raw/proof" "$data" "$1"
    if [[ $1 == check ]];then
        py a36_balance "$raw/proof" "$data" --check
    else
        py a36_balance "$raw/proof" "$data"
    fi
}
d6() {
    local mode=$1 folder=$2
    local reverse=()
    local flag=0
    if [[ $mode == replay ]];then
        reverse=(--reverse)
        flag=1
    fi
    py a36_d6 compile "$data" "$work/d6" "$folder"
    py a36_d6 solve "$data" "$work/d6" "$folder" "${reverse[@]}"
    py a36_d6_extra "$data" "$work/d6" "$folder" "$flag"
    if [[ $flag == 1 ]];then
        "${PYTHON:-python3}" -B -c 'from pathlib import Path
import sys
sys.path.insert(0,sys.argv[1])
from a36_d6_common import build_saturated
build_saturated(Path(sys.argv[2]))' "$t" "$work/d6"
    fi
    py a36_d6_common "$data" "$work/d6" "$folder" "${reverse[@]}"
    py a36_d6_report "$mode" "$data" "$work/d6" "$folder" "$folder"
}
d6_replay() {
    d6 replay "$work/replay"
    for f in "$work"/replay/d6-*.tsv "$work"/replay/wider/d6-*.tsv;do
        if [[ $(basename "$f") != d6-products.tsv ]];then
            cmp "$f" "$raw/d6/${f#"$work/replay/"}"
        fi
    done
}
certify() {
    proof fit
    proof check
    py a36_literal "$raw/proof" "$data" "$raw/proof"
    py a36_leaf "$data" "$raw/leaf"
    d6 full "$raw/d6"
    d6_replay
    bash "$t/a35_d2_build.sh" "${A36_D2_BUILD:-$(dirname "$tool")}" "$work/four" four
    py a36_d2_wide "$data" "$raw/d2" "$work/four"
    py a36_d2_losses "$data" "$raw/d2" fit
    py a36_d2_losses "$data" "$raw/d2" check
    py a36_d2 "$data" "$raw/d2"
}
snapshots() {
    py t36_stream verify "$h" "$data"
    py t36_compare "$data" "$h" "$1" "${@:2}"
    py u36_refill "$data" "$h" "$1"
    py t36_reads "$data" "$h" "$1"
}
temporal() {
    py t36_stream founders "$h" "$data"
    py t36_stream local "$h" "$data"
    py t36_forecast "$data" "$h"
    py t36_stream extension "$h" "$data"
    py t36_audit report "$h" "$data"
    snapshots "$large/t36" --redo
    py t36_audit native "$h" "$data"
}
enrich() {
    py b36_enrich "$e" "$data"
    py b36_enrich_chart "$tool" "$e" "$data"
    bash "$t/b36_incidence.sh" "$e"
    py b36_enrich_report "$e" "$data"
}
siblings() {
    "${CXX:-g++}" -std=c++20 -O3 -march=native "$t/b36_dependency.cpp" -lgmpxx -lgmp -o "$work/dependency"
    py b36_siblings "$work/dependency" "$last/enrichment" "$last/replies/B35" "$r/test-B35" "$@"
    py b36_siblings "$work/dependency" "$e" "$r/B36" "$r/test-B36" "$@"
    py b36_credit "$last/replies" "$r" "$raw/replies" "$@"
}
replies() {
    mkdir -p "$raw/replies"
    py b36_fixture >"$raw/replies/fixture.txt"
    py b36_reply collect "$r" "$data"
    py b36_reply audit "$r" "$data"
    siblings
}
distance_tables() {
    py b36_distance_report "$z" "$data" "$1"
    py b36_coverage "$z" "$data" "$1"
    py b36_radius "$z" "$1"
    py b36_next "$z"
}
distances() {
    local base=$last/distance/batch/37653-all.tsv
    py b36_distance "$z" "$data" prepare
    B28_SERIAL=1 bash "$t/b28_distance_two.sh" "$z" "$data/larch3-A19-B19.eMcgLgLA/enrichment/obs.txt" \
        "$last/enrichment/full/restricted.tsv" "$(tail -1 "$pub/b35-enrich-result.tsv"|cut -f6)"
    py b36_price "$z"
    for branch in duo batch;do
        for phase in frontiers anchors literal;do py b36_distance "$z" "$data" "$phase" "$branch";done
    done
    bash "$t/b36_distance_controls.sh" "$z" "$base"
    py b36_delta "$z" "$data" build 1880 10814 41272
    py b36_overlap "$z" "$data"
    py b36_next "$z" "$e/full/restricted.tsv"
    distance_tables "$raw/distance"
}
case "$cmd" in
    all)
        py a19_scores "$tool" "$raw/scores" "$data"
        cmp "$raw/scores/scores.tsv" "$pub/scores.tsv"
        walk
        symbolic
        certify
        temporal
        enrich
        replies
        distances ;;
    small)
        mkdir -p "$work/walk"
        py c36_debits small "$work/d6"
        py u35_core "$work/walk"
        native u35_native "$work/walk/solver" -I"$work/walk"
        small
        symbolic ;;
    check)
        py a36_balance "$raw/proof" "$data" --check
        snapshots "$work/contrast"
        diff -qr "$large/t36" "$work/contrast"
        distance_tables "$work/distance"
        diff -qr "$raw/distance" "$work/distance"
        py b36_credit "$last/replies" "$r" "$raw/replies" --check
        py b36_fixture | cmp - "$raw/replies/fixture.txt" ;;
    audit)
        proof check
        d6_replay
        py a36_d2_losses "$data" "$raw/d2" check
        py t36_audit native "$h" "$data"
        snapshots "$work/repeat" --redo
        diff -qr "$large/t36" "$work/repeat"
        py b36_enrich_report --check "$e" "$data"
        py b36_reply check "$r" "$data"
        siblings --check
        (raw=$work; u=$raw/unified; o=$raw/obstructions
         walk; symbolic; py a36_leaf "$data" "$raw/leaf")
        for study in symbolic obstructions unified leaf;do
            while IFS= read -r -d '' f;do
                cmp "$f" "$work/${f#"$raw/"}"
            done < <(find "$raw/$study" -type f ! -name '*time.tsv' ! -name catalogue.tsv -print0)
        done ;;
    *) echo "unknown component $cmd" >&2; exit 2 ;;
esac
