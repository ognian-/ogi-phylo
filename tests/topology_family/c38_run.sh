#!/usr/bin/env bash
# Native acquisitions and independently executable replay components.
# Run through publication/benchmark-a38-b38.sh for the sealed study.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE U34_ROWS U34_CATALOG
t=$(dirname "$(realpath "$0")")
cmd=$1 data=$2 raw=$3 large=$4 work=$5 tool=$6
last=$data/larch3-A37-B37.6OgQcjBT
pub=$t/../../publication/A37-B37
e=$large/enrichment r=$large/replies z=$large/distance h=$large/temporal
u=$raw/unified o=$raw/obstructions
py() { "${PYTHON:-python3}" -B "$t/$1.py" "${@:2}"; }
native() { "${CXX:-g++}" -std=c++20 -O3 -march=native "$t/$1.cpp" "${@:3}" -o "$2"; }
symbolic() {
    py s38_trials "$raw/symbolic"
    for args in "4 8 4" "4 10 5";do
        read -r low high arity <<<"$args"
        py s38_five "$raw/symbolic" "$low" "$high" "$arity"
    done
    native s38_fitch "$work/physical" -Wall -Wextra -Werror
    py s38_fitch "$work/physical" "$raw/symbolic"
    py s38_ladder "$raw/symbolic" "$work/physical"
    native s38_floors "$work/floors" -Wall -Wextra -Werror
    py s38_floors "$raw/symbolic" "$work/floors"
    native a38_sites "$work/cube" -Wall -Wextra -Werror
    py a38_vectors catalogue "$raw/symbolic" "$work/cube"
    native s38_components "$work/components" -Wall -Wextra -Werror
    "$work/components" >"$raw/symbolic/s38-sites-components.tsv"
    py s38_prices "$raw/symbolic" "$work/cube"
    native s38_facets "$work/facets" -Wall -Wextra -Werror
    py s38_facets "$raw/symbolic" "$work/facets" "$work/cube"
    py s38_midpoints "$raw/symbolic"
}
obstructions() {
    mkdir -p "$o"
    py a38_examples "$o"
    py a38_d6_small "$o"
    py a38_d2_small "${pendant:--}" "$o"
    py u38_keys "$o"
    native u35_census "$work/batch" -I"$work/walk" -Wall -Wextra -Werror
    native u38_policy "$work/policy" -Wall -Wextra -Werror
    py u38_parity "$work/batch" "$work/policy" "$work/walk" "$o"
    py u38_joint "$work/batch" "$work/policy" "$work/walk" "$o"
    native u36_files "$work/files" -Wall -Wextra -Werror
    py u36_file_audit "$o"
    py u36_files "$o" "$work/files"
    py u38_gather "$work/gather" "$o"
    py u38_damage "$o"
    native u38_guard_check "$work/guards" -I"$work/gather" -Wall -Wextra -Werror
    py u38_tips "$o" "$work/guards"
    py u38_spr "$work/spr" "$o" "$work/gather/gather" "$work/guards"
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
    local group phase k
    py u38_frame "$data" "$u"
    py u36_build "$work/walk" "$data" "$u"
    for group in real donor random;do
        py u31_oracle "$work/walk/centroid" "$u/$group"
        for phase in run grade;do py u38_walk "$phase" "$work/walk" "$data" "$u" "$group";done
    done
    py u38_walk grade "$work/walk" "$data" "$u" summary
    py u38_walk steer "$work/walk" "$data" "$u"
    py u38_pool "$u"
    py u38_response "$work/walk" "$u" build
    for group in real donor random summary;do py u38_response "$work/walk" "$u" "$group";done
    obstructions
    py u38_walk old "$work/walk" "$data" "$o"
    for k in old 10 11 12;do py u36_cross "$work/walk" "$data" "$u" "$o" "$k" U38;done
    py u38_walk bills "$work/walk" "$data" "$u" "$o"
    py u38_deadlines "$u"
    py u38_stall "$work/walk" "$u" "$o"
    py u38_ungate "$work/walk" "$o"
}
d6_replay() {
    py a38_d6 "$data" "$work/d6-reverse" "$work/reverse" reverse "$raw/d6"
}
screen() {
    py a38_d2_screen "$data" "$work/decisions" audit
    for name in d2-pair-screen d2-choices;do cmp "$work/decisions/$name.tsv" "$raw/d2/$name.tsv";done
}
certify() {
    py a38_campaign "$raw/proof" "$data" fit
    py a38_campaign "$raw/proof" "$data" check
    py a38_counter "$raw/proof"
    py a38_portfolio "$raw/proof"
    py a38_d6 "$data" "$work/d6-fit" "$raw/d6" fit
    d6_replay
    py a38_d2_screen "$data" "$raw/d2" screen
    screen
    bash "$t/a35_d2_build.sh" "$A38_D2_BUILD" "$work/joint" joint
    py a38_d2_screen "$data" "$raw/d2" price "$work/joint"
    py a38_d2_price "$data" "$raw/d2" "$pendant"
    py a38_d2 "$data" "$raw/d2"
}
prefit() {
    py t37_fit "$data" "$t/t38_fitted.json" "${last##*/}"
    py t37_depth "$data" "$t/t38_depth.json" "${last##*/}"
}
snapshots() {
    py t38_stream verify "$h" "$data"
    py t38_compare "$data" "$h" "$1"
    py t38_reads "$data" "$h" "$1"
    py t38_third "$data" "$h" "$1"
    py t38_lifetime "$data" "$1"
}
temporal() {
    prefit
    py t38_stream founders "$h" "$data"
    py t38_stream local "$h" "$data"
    py t38_forecast "$data" "$h"
    py t38_stream extension "$h" "$data"
    py t38_stream report "$h" "$data"
    snapshots "$large/t38"
    py t38_stream native "$h" "$data"
}
enrich() {
    py b38_enrich draw "$e" "$data"
    py b38_enrich chart "$e" "$data" "$tool"
    bash "$t/b36_incidence.sh" "$e"
    py b38_enrich report "$e" "$data"
}
siblings() {
    bash "$t/b37_build.sh" "$work/market"
    native b38_witness "$work/market/witness" -I"$t" -I"$work/market" -lgmpxx -lgmp
    local src tag task bin
    for tag in B37 B38;do
        src=$last
        if [[ $tag == B38 ]];then src=$large;fi
        for task in b37_fees b37_round b38_witness;do
            bin=dependency
            if [[ $task == b38_witness ]];then bin=witness;fi
            py "$task" "$work/market/$bin" "$src/enrichment" "$src/replies/$tag" "$r/test-$tag" \
               "$work/term-$tag" "$@"
        done
    done
}
replies() {
    mkdir -p "$raw/replies"
    py b36_fixture >"$raw/replies/fixture.txt"
    py b38_enrich reply-collect "$r" "$data"
    py b38_enrich reply-audit "$r" "$data"
    siblings
    py c38_debits accounts "$data" "$raw" "$large"
}
distance_tables() {
    for stage in proofs union two;do py b38_distance "$z" "$data" "$stage" "$1";done
    py b38_extra_report "$z" "$data" "$1"
    py b38_next "$z" "$1"
}
distances() {
    local base=$last/distance/batch/37041-all.tsv
    py b38_distance "$z" "$data" prepare
    B28_SERIAL=1 bash "$t/b28_distance_two.sh" "$z" "$data/larch3-A19-B19.eMcgLgLA/enrichment/obs.txt" \
        "$last/enrichment/full/restricted.tsv" "$(tail -1 "$pub/b37-enrich-result.tsv"|cut -f6)"
    py b38_distance "$z" "$data" compile
    for branch in duo batch;do
        for phase in frontiers anchors literal;do py b38_distance "$z" "$data" "$phase" "$branch";done
    done
    bash "$t/b36_distance_controls.sh" "$z" "$base"
    py b38_delta "$z" "$data"
    py b38_distance "$z" "$data" audit "$raw/distance"
    for phase in prepare price audit;do py b38_extra "$z" "$data" "$phase";done
    py b38_next "$z" "$raw/distance" "$e/full/restricted.tsv"
    distance_tables "$raw/distance"
}
case "$cmd" in
    walk) walk ;;
    all)
        py a19_scores "$tool" "$raw/scores" "$data"
        cmp "$raw/scores/scores.tsv" "$pub/scores.tsv"
        native a38_sites "$work/sites" -Wall -Wextra -Werror
        py a38_sites "$data" "$raw/scores" run "$work/sites"
        pendant=$work/pendant
        py a38_d2_pendant "$A38_D2_BUILD" "$pendant"
        walk
        symbolic
        certify
        py a38_vectors run "$data" "$raw" "$work/sites"
        native a38_screen "$work/screen" -Wall -Wextra -Werror
        py a38_branches "$data" "$raw" run "$work/sites" "$work/screen"
        temporal
        enrich
        replies
        distances ;;
    check)
        py a38_sites "$data" "$raw/scores" read
        native a38_sites "$work/sites" -Wall -Wextra -Werror
        py a38_vectors check "$data" "$raw" "$work/sites"
        native a38_screen "$work/screen" -Wall -Wextra -Werror
        py a38_branches "$data" "$raw" check "$work/sites" "$work/screen"
        py u38_deadlines "$u" --check
        py a38_d2_price "$data" "$raw/d2" check
        py a38_counter "$raw/proof" --check
        py a38_portfolio "$raw/proof" --check
        prefit
        snapshots "$work/contrast"
        diff -qr "$large/t38" "$work/contrast"
        distance_tables "$work/distance"
        diff -qr "$raw/distance" "$work/distance"
        py b36_fixture | cmp - "$raw/replies/fixture.txt" ;;
    audit)
        if [[ ! -x $work/sites ]];then native a38_sites "$work/sites" -Wall -Wextra -Werror;fi
        py a38_sites "$data" "$raw/scores" check "$work/sites"
        py a38_campaign "$raw/proof" "$data" check
        d6_replay
        screen
        py a38_d2 "$data" "$raw/d2"
        py t38_stream native "$h" "$data"
        py b38_enrich restore "$e" "$data"
        py b38_enrich check "$e" "$data"
        py b38_enrich reply-check "$r" "$data"
        siblings --check
        (raw=$work; u=$raw/unified; o=$raw/obstructions
         walk; symbolic)
        py c37_compare "$raw" "$work" symbolic obstructions unified ;;
    *) echo "unknown component $cmd" >&2; exit 2 ;;
esac
