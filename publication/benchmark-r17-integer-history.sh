#!/usr/bin/env bash
# Read-only accounting of selected d6/d7 predecessors. Membership is checked
# against the release inputs, and every parent includes the discovery bytes.
set -euo pipefail
export LC_ALL=C
(( $# == 1 )) || { echo 'usage: benchmark-r17-integer-history.sh RESULTS_ROOT' >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
cd -- "$1"
h5=larch3-reconstruction.NDxMK0g2
h6=larch3-partitions.6pxRvfIZ
h7=larch3-banks.eLMNkfgH
h8=larch3-adaptive.cu6rMwqZ
h9=larch3-challengers.DbpbLTAU
h10=larch3-temporal.EpAFvvTL
field(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
digest(){ sha256sum -- "$1"|cut -d' ' -f1; }
line(){ (IFS=$'\t'; printf '%s\n' "$*"); }
arg(){ awk -v k="$2" -v fallback="${3-}" '{for(i=1;i<NF;i++)if($i==k){print $(i+1); found++}} END{if(!found && length(fallback))print fallback;else if(found!=1)exit 1}' "$1"; }
details='start_pass passes state_rows branch_work last_pack_n last_pack_d'
line case id parent policy cap seconds lower upper version work cumulative_certify cumulative_with_evidence verify cumulative_verify_with_evidence $details source_sha256 proof_sha256 state_sha256 actual_ua observations_sha256 reference_sha256 receipt
declare -A dirs work charged verify proofs
stage(){
    local id=$1 parent=$2 path=$3 cmd=$4 policy=$5 lineage=${6-}
    local json=$path/RESULT.json cap sec through internal prior total state row
    local verified v lb ub ua obs ref source proof w checks
    row=$(field "$json" 'verified proof_version lower_bound upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 proof_sha256 work verify_work')
    read -r verified v lb ub ua obs ref source proof w checks <<<"$row"
    [[ $verified == true && $ua == 0 && $obs == "$observations" && $ref == "$reference" && $ub == "$upper" &&
        $source == "$(digest "$path/source.pb")" && $proof == "$(digest "$path/proof.txt")" ]]
    state=$(digest "$path/discovery.bin")
    if [[ $parent == - ]];then
        local opening=$path/../RUN.json
        row=$(field "$opening" 'work_limit seconds work verify_work')
        read -r cap sec through internal <<<"$row"
        [[ $(arg "$cmd" --seconds) == "$sec" && $(digest "$(arg "$cmd" --source)") == "$original" ]]
        [[ $(field "$path/../RESULT.json" witness_sha256) == "$source" ]]
        total=$w
    else
        [[ $(field "$json" prior_proof_sha256) == "${proofs[$parent]}" ]]
        if [[ $cmd == "$h5/further.sh" ]];then
            row=$(awk '$1=="check" && $2=="further7"{print $3,$4,$5}' "$cmd")
            read -r prior cap sec <<<"$row"
            prior=$h5/$prior
        else
            prior=$(arg "$cmd" --resume)
            cap=$(arg "$cmd" --work)
            sec=$(arg "$cmd" --seconds)
            if [[ $policy != default ]];then
                if [[ $policy == compact ]];then
                    [[ $(arg "$cmd" --branch-percent) == 100 && $(arg "$cmd" --branch-bank) == compact ]]
                else
                    [[ $(arg "$cmd" --branch-percent) == 0 ]]
                fi
            fi
            case $policy in
                refit) [[ $(arg "$cmd" --probe) == refit ]] ;;
                guards) grep -qw -- --guards "$cmd" ;;
                integer) grep -qw -- --early-challenger "$cmd" ;;
            esac
        fi
        local file
        for file in proof.txt source.pb discovery.bin;do cmp "${dirs[$parent]}/$file" "$prior/$file";done
        cmp "$path/source.pb" "$prior/source.pb"
        total=$((work[$parent]+w))
        through=$((charged[$parent]+w))
        internal=$((verify[$parent]+checks))
    fi
    (( w <= cap ))
    if [[ $lineage ]];then
        row=$(awk -v d="$path" '$1==d' "$lineage")
        [[ $row == "$(line "$path" "$lb" "$ub" "$w" "$total" "$proof" "${proofs[$parent]:--}" "$state")" ]]
    fi
    dirs[$id]=$path
    work[$id]=$total
    charged[$id]=$through
    verify[$id]=$internal
    proofs[$id]=$proof
    row=$(awk -v name=discovery -f "$here/benchmark-banks.object.awk" "$json"|awk -v keys="$details" -f "$here/bench-json.awk")
    line "$sample" "$id" "$parent" "$policy" "$cap" "$sec" "$lb" "$ub" "$v" "$w" "$total" "$through" "$checks" "$internal" "$row" "$source" "$proof" "$state" "$ua" "$obs" "$ref" "$path"
}
for sample in d6 d7;do
    pins=$(awk -v d="$sample" '$1==d{print $3,$6,$9,$10}' "$here/benchmark-r16-release.tsv")
    read -r original upper observations reference <<<"$pins"
    lineage=
    if [[ $sample == d7 ]];then lineage=$h8/lineage.tsv;fi
    stage solve - "$h5/cold/fresh-$sample/run/certificate" "$h5/cold/fresh-$sample/solve.cmd" default "$lineage"
    parent=solve
    for pass in 1 2;do
        base=$h5/growth/s0-$sample/pass-$pass
        stage pass$pass "$parent" "$base/run" "$base/certify.cmd" default "$lineage"
        parent=pass$pass
    done
done
stage further pass2 "$h5/further7" "$h5/further.sh" default "$lineage"
parent=further
for id in carry resume last projection;do
    policy=default
    if [[ $id == projection ]];then policy=grow;fi
    stage "$id" "$parent" "$h6/$id/d7" "$h6/$id/d7.cmd" "$policy" "$lineage"
    parent=$id
done
for id in control7 control7b compact7;do
    policy=grow
    if [[ $id == compact7 ]];then policy=compact;fi
    stage "$id" "$parent" "$h7/$id/run" "$h7/$id/cmd" "$policy" "$lineage"
    parent=$id
done
stage confirm7 compact7 "$h8/confirm7/run" "$h8/confirm7/cmd" guards "$lineage"
for id in late-first-early-challenger late-first-guards late-early-challenger late-guards;do
    parent=control7b
    policy=integer
    if [[ $id == late-first-* ]];then parent=control7;fi
    if [[ $id == *-guards ]];then policy=guards;fi
    stage "$id" "$parent" "$h9/$id/run" "$h9/$id/cmd" "$policy" "$h9/$id/lineage.tsv"
done
base=$h10/main/control7/refit
stage refit control7 "$base/run" "$base/producer.cmd" refit "$base/lineage.tsv"
