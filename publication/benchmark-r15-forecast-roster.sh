#!/usr/bin/env bash
# Standalone offline planning only. Use separate fit and assessment commands.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo 'usage: roster R14 R15 NEW_DIR' >&2; exit 1; }
r=$(realpath -e -- "$1")
e=$(realpath -e -- "$2")
mkdir -- "$3"
out=$(realpath -e -- "$3")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
for target in nominate score cross; do
    src="$here/benchmark-r15-forecast"
    if [[ $target != nominate ]]; then src+=-$target; fi
    "${CXX:-g++}" -std=c++20 -Wall -Wextra -Wpedantic -O2 "$src.cpp" -o "$out/$target"
done
entry(){
    local label=$1 dir=$2 count=$3
    for (( frame=1; frame<=count; ++frame ));do
        "$here/benchmark-r15-forecast-plan.sh" "$out/nominate" "$dir" "$frame" "$out/$label-$frame"
    done
}
for d in d3 d4;do
    entry base-$d "$r/growth/$d-base" 2
    entry more-$d "$r/growth/$d-more" 4
    entry tail-$d "$r/growth/$d-tail" 2
    entry next-$d "$e/growth/$d-base" 2
    if [[ -f $e/growth/$d-more/RESULT.json ]]; then
        entry follow-$d "$e/growth/$d-more" 4
    fi
done
entry control-d1 "$r/contact/control/run" 2
entry one-d1 "$r/contact/one/run" 1
entry mixed-d1 "$e/contact/mixed/run" 1
entry complements-d1 "$e/contact/complements/run" 1
