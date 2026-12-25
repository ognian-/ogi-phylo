#!/usr/bin/env bash
# Native acquisitions and independently executable replay components.
# Run through publication/benchmark-a37-b37.sh for the sealed study.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE U34_ROWS U34_CATALOG
t=$(dirname "$(realpath "$0")")
cmd=$1 data=$2 raw=$3 large=$4 work=$5 tool=$6
last=$data/larch3-A36-B36.csBR6g6O
pub=$t/../../publication/A36-B36
e=$large/enrichment r=$large/replies z=$large/distance h=$large/temporal
u=$raw/unified o=$raw/obstructions
py() { "${PYTHON:-python3}" -B "$t/$1.py" "${@:2}"; }
native() { "${CXX:-g++}" -std=c++20 -O3 -march=native "${@:3}" "$t/$1.cpp" -o "$2"; }
symbolic() {
    py s37_trials "$raw/symbolic"
    py s37_separator_trials "$raw/symbolic"
}
obstructions() {
    mkdir -p "$o"
    native u35_census "$work/batch" -I"$work/walk"
    py u36_census "$work/batch" "$o"
    py u36_cell_check "$work/walk" "$o"
    py u37_contingent "$work/batch" "$o"
    py u37_witness "$work/batch" "$work/walk" "$o"
    py u37_example "$work/walk" "$o"
    py u37_parity "$work/batch" "$work/walk" "$o"
    native u36_files "$work/files" -Wall -Wextra -Werror
    py u36_file_audit "$o"
    py u36_files "$o" "$work/files"
    py u37_probes "$work/probes"
    py u37_repair "$work/probes/calibration.txt" "$t/u37_fitted.json" --verify
    py u37_probes "$work/probes" "$t/u37_fitted.json"
    py u37_held "$work/probes" "$o"
    py b36_fixture >"$o/fixture.txt"
}
small() {
    mkdir -p "$work/walk"
    py c36_debits small "$work/d6"
    py u35_core "$work/walk"
    native u35_native "$work/walk/solver" -I"$work/walk"
    obstructions
    symbolic
}
if [[ $cmd == small ]];then
    small
    exit
fi

walk() {
    py u37_frame "$data" "$u"
    py u36_build "$work/walk" "$data" "$u"
    for g in real donor random;do
        py u31_oracle "$work/walk/centroid" "$u/$g"
        py u37_walk "$work/walk" "$u" "$g"
        py u37_grade "$data" "$u" "$work/walk" "$g"
    done
    py u37_grade "$data" "$u" "$work/walk" summary
    py u37_steer "$u" "$u"
    obstructions
    for k in old 10 11 12;do py u36_cross "$work/walk" "$data" "$u" "$o" "$k" U37;done
    py u37_old "$work/walk" "$data" "$o"
    "${PYTHON:-python3}" -B -c 'from pathlib import Path
import sys
sys.path.insert(0,sys.argv[1])
from u36_bills import run
run(Path(sys.argv[2]),Path(sys.argv[3]),"u37")' "$t" "$u" "$o"
}
d6() {
    local mode=$1 folder=$2
    py a37_d6 "$data" "$work/d6-$mode" "$folder" "$mode"
    py a37_d6_report "$data" "$work/d6-$mode" "$folder" "$folder" "$mode"
}
d6_replay() {
    d6 reverse "$work/reverse"
    py c37_debits reverse "$raw/d6" "$work/reverse"
}
screen() {
    py a37_d2_screen "$data" "$work/decisions" --audit
    for name in d2-pair-screen d2-choices;do cmp "$work/decisions/$name.tsv" "$raw/d2/$name.tsv";done
}
certify() {
    py a37_campaign "$raw/proof" "$data" fit
    py a37_campaign "$raw/proof" "$data" check
    py a37_counter "$raw/proof"
    py a37_leaf "$data" "$raw/leaf"
    d6 fit "$raw/d6"
    d6_replay
    py a37_d2_screen "$data" "$raw/d2"
    screen
    bash "$t/a35_d2_build.sh" "${A37_D2_BUILD:-$(dirname "$tool")}" "$work/joint" joint
    py a37_d2_native "$data" "$raw/d2" "$work/joint"
    py a37_d2 "$data" "$raw/d2"
}
prefit() {
    py t37_fit "$data" "$t/t37_fitted.json"
    py t37_depth "$data" "$t/t37_depth.json"
}
snapshots() {
    py t37_stream verify "$h" "$data"
    py t37_compare "$data" "$h" "$1"
    py t37_reads "$data" "$h" "$1"
}
temporal() {
    prefit
    py t37_stream founders "$h" "$data"
    py t37_stream local "$h" "$data"
    py t37_forecast "$data" "$h"
    py t37_stream extension "$h" "$data"
    py t37_stream report "$h" "$data"
    snapshots "$large/t37"
    py t37_stream native "$h" "$data"
}
enrich() {
    py b37_enrich draw "$e" "$data"
    py b37_enrich chart "$e" "$data" "$tool"
    bash "$t/b36_incidence.sh" "$e"
    py b37_enrich report "$e" "$data"
}
siblings() {
    bash "$t/b37_build.sh" "$work/market"
    local src tag
    for tag in B36 B37;do
        src=$last
        if [[ $tag == B37 ]];then src=$large;fi
        for task in b37_fees b37_round;do
            py "$task" "$work/market/dependency" "$src/enrichment" "$src/replies/$tag" "$r/test-$tag" \
               "$work/term-$tag" "$@"
        done
    done
}
replies() {
    mkdir -p "$raw/replies"
    py b36_fixture >"$raw/replies/fixture.txt"
    py b37_enrich reply-collect "$r" "$data"
    py b37_enrich reply-audit "$r" "$data"
    siblings
    py c37_debits accounts "$data" "$raw" "$large"
}
distance_tables() {
    for stage in proofs union two;do py b37_coverage "$z" "$data" "$1" "$stage";done
    py b37_distance "$z" "$data" next
    py b37_menu "$z" "$1"
}
distances() {
    local base=$last/distance/batch/40654-all.tsv
    py b37_distance "$z" "$data" prepare
    B28_SERIAL=1 bash "$t/b28_distance_two.sh" "$z" "$data/larch3-A19-B19.eMcgLgLA/enrichment/obs.txt" \
        "$last/enrichment/full/restricted.tsv" "$(tail -1 "$pub/b36-enrich-result.tsv"|cut -f6)"
    py b37_distance "$z" "$data" compile
    for branch in duo batch;do
        for phase in frontiers anchors literal;do py b37_distance "$z" "$data" "$phase" "$branch";done
    done
    bash "$t/b36_distance_controls.sh" "$z" "$base"
    py b37_distance "$z" "$data" delta
    py b37_coverage "$z" "$data" "$raw/distance" audit
    py b37_distance "$z" "$data" next "$e/full/restricted.tsv"
    distance_tables "$raw/distance"
}
case "$cmd" in
    walk) walk ;;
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
    check)
        py a37_counter "$raw/proof" --check
        prefit
        snapshots "$work/contrast"
        diff -qr "$large/t37" "$work/contrast"
        distance_tables "$work/distance"
        diff -qr "$raw/distance" "$work/distance"
        py b36_fixture | cmp - "$raw/replies/fixture.txt" ;;
    audit)
        py a37_campaign "$raw/proof" "$data" check
        d6_replay
        screen
        py a37_d2 "$data" "$raw/d2"
        py t37_stream native "$h" "$data"
        py b37_enrich restore "$e" "$data"
        py b37_enrich check "$e" "$data"
        py b37_enrich reply-check "$r" "$data"
        siblings --check
        (raw=$work; u=$raw/unified; o=$raw/obstructions
         walk; symbolic; py a37_leaf "$data" "$raw/leaf")
        py c37_compare "$raw" "$work" symbolic obstructions unified leaf ;;
    *) echo "unknown component $cmd" >&2; exit 2 ;;
esac
