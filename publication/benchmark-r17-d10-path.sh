#!/usr/bin/env bash
# Compare states from the two fixed-cap runs, the default invocation and
# the first run's two extensions. Never infer identity from score alone.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 1 )) || die 'usage: benchmark-r17-d10-path.sh R17_ARCHIVE'
base=$(realpath -e -- "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
state() {
    if [[ -s $1/discovery.bin ]];then digest "$1/discovery.bin";else echo -;fi
}
tab panel stage policy lower work cumulative_work cumulative_verify rows numerator denominator state_sha256 matching_stage
for panel in cold repeat default;do
    dir=$base/$panel/d10
    if [[ $panel == default ]];then dir=$base/more/default-d10; fi
    sol=$dir/solution
    [[ $(fields "$sol/RESULT.json" 'verified witness_total') == "$(tab true 629)" ]] || die 'different tree score'
    "$here/benchmark-r17-release-stages.sh" "$dir" > "$tmp/stages"
    while read -r n policy low winner work total checks num den rows;do
        step=$sol/step-$n
        if [[ $winner == true || $n == - ]];then step=$sol/certificate;fi
        sha=$(state "$step")
        if [[ $sha != - ]];then
            cmp "$sol/witness.pb" "$step/source.pb"
            if [[ $panel == cold ]]; then printf '%s\n' "cold/$n" > "$tmp/$sha";fi
        fi
        matched=-
        if [[ -s $tmp/$sha ]];then matched=$(cat "$tmp/$sha");fi
        tab "$panel" "$n" "$policy" "$low" "$work" "$total" "$checks" "$rows" "$num" "$den" "$sha" "$matched"
    done < <(tail -n +2 "$tmp/stages" | cut -f4,5,9,13,14,16,17,28-30)
    if [[ $panel == cold ]];then
        read -r full billing < <(fields "$sol/RUN.json" 'work verify_work')
        while read -r n low cost cumulative meter num den rows proof;do
            step=$base/extend-d10/$n/run
            cmp "$sol/witness.pb" "$step/source.pb"
            [[ $proof == "$(digest "$step/proof.txt")" ]] || die 'different continuation receipt'
            sha=$(state "$step")
            billing=$((billing+meter))
            if [[ $sha != - ]];then printf '%s\n' "extension/$n" > "$tmp/$sha";fi
            tab extension "$n" stagger "$low" "$cost" "$((full+cumulative))" "$billing" "$rows" "$num" "$den" "$sha" -
        done < <(tail -n +2 "$here/R17-extend.tsv" | cut -f3,5-8,11-14)
    fi
done
