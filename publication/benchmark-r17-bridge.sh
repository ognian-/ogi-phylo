#!/usr/bin/env bash
# Connect the intervention on a previous literal to the actual cold search.
# Match physical checkpoint and literal bytes, without assuming proof
# identity or treating a matching integer bound as an identical search.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 1 )) || die 'usage: benchmark-r17-bridge.sh R17_ARCHIVE'
base=$(realpath -e -- "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
tab panel case pilot pilot_blocks stage policy lower cap work verify_work cumulative_work cumulative_verify \
    rows pack_n pack_d witness_sha256 state_sha256 matching_arm matching_step control_cumulative_work
for panel in cold repeat defaults; do
    for id in d6 d7;do
        d="$base/$panel/$id"
        if [[ $panel == defaults ]]; then d="$base/defaults/default-$id"; fi
        sol="$d/solution"
        witness=$(digest "$sol/witness.pb")
        read -r _ _ src _ _ _ _ _ obs ref < <(row "$here/benchmark-r17-release.tsv" "$id")
        [[ $(fields "$sol/RESULT.json" 'verified source_sha256 observations_sha256 reference_sha256 witness_sha256') == \
           "$(tab true "$src" "$obs" "$ref" "$witness")" ]] || die 'unmatched founder'
        pilot=- blocks=-
        if [[ -f $sol/evidence/RESULT.json ]]; then
            read -r pilot blocks < <(fields "$sol/evidence/RESULT.json" 'lower_bound starter_blocks')
        fi
        "$here/benchmark-r17-release-stages.sh" "$d" > "$tmp/stages"
        while read -r step policy lower winner work verify cumulative checks cap pn pd rows; do
            stage=$sol/step-$step
            if [[ $winner == true || $step == - ]]; then stage=$sol/certificate;fi
            state=-
            if [[ -f $stage/discovery.bin ]];then
                [[ $(digest "$stage/source.pb") == "$witness" ]] || die 'checkpoint source changed'
                state=$(digest "$stage/discovery.bin")
            fi
            match=$(awk -F '\t' -v id="$id" -v src="$witness" -v state="$state" -v low="$lower" -v n="$rows" '
                $1==id && $37==src && $39==state && state!="-" {
                    if($20!=low || $28!=n || found++)exit 1
                    print $2 FS $3 FS $10
                }
                END {if(!found)print "-" FS "-" FS "-"}' "$here/R17-integer.tsv")
            tab "$panel" "$id" "$pilot" "$blocks" "$step" "$policy" "$lower" "$cap" "$work" "$verify" \
                "$cumulative" "$checks" "$rows" "$pn" "$pd" "$witness" "$state" "$match"
        done < <(tail -n +2 "$tmp/stages" | cut -f4,5,9,13-17,27-30)
    done
done
