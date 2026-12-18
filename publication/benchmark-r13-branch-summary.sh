#!/usr/bin/env bash
# Recompute the paired summary without invoking the optimizer or verifier.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || exit 2
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
bank=$2
work=$3
[[ ( $bank == compact || $bank == full ) && $work =~ ^[1-9][0-9]*$ ]] || exit 2
cd "$1"
sha256sum --quiet -c trial.sha256 inputs.sha256
field() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
member() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1" >"$2.json"; }
hash() { sha256sum -- "$1" | cut -d' ' -f1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
die() { echo "$PWD $*" >&2; exit 1; }
identity='verified proof_version lower_bound upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 proof_sha256'
cost='work verify_work elapsed_ns peak_bytes'
report='status start_pass startup_work restore_fit_work state_work solves pivots last_pack_n last_pack_d branch_nodes branch_leaves branch_pivots branch_work branch_ns branch_rows branch_violations branch_repairs survivors branch_proved branch_timeout limited'
frozen='target rows columns initial_rows discarded_prefix_bytes separated excluded sampled separation_work pin_work full_sha256 initial_sha256'
strong='candidates trials trial_pivots trial_work trial_closed retained_closed changed_splits'
expected=$(awk '$1=="d10"{print $7,$8}' "$here/../docs/atg/horizons_intervals.tsv")
parent=$(field parent.json "$identity")
read -r ok version target upper ua obs ref source proof <<<"$parent"
[[ $ok == true && $ua == 0 && "$obs $ref" == "$expected" && $source == "$(hash seed/source.pb)" &&
   $proof == "$(hash seed/proof.txt)" ]] || die 'invalid starting proof'
checkpoint=$(hash seed/discovery.bin)
check_arm() (
    local arm=$1
    cd "$arm"
    sha256sum --quiet -c files.sha256
    cmp producer.json run/RESULT.json
    cmp ../seed/source.pb replay/source.pb
    cmp run/proof.txt replay/proof.txt
    checked=$(field checked.json "$identity")
    read -r good v lb ub root o r s p <<<"$checked"
    [[ $good == true && $root == "$ua" && $o == "$obs" && $r == "$ref" && $s == "$source" &&
       $p == "$(hash replay/proof.txt)" && $ub == "$upper" && $lb -ge $target &&
       $checked == "$(field producer.json "$identity")" ]] || die 'independent replay mismatch'
    [[ $(field producer.json 'starter_lower prior_proof_sha256') == "$(tab "$target" "$proof")" ]] || die 'wrong parent'
    cost_data=$(field producer.json "$cost")
    read -r generated verified elapsed peak <<<"$cost_data"
    replay=$(field checked.json verify_work)
    read -r cert improvement <<<"$(field producer.json 'certify_work improvement_work')"
    (( generated == cert + improvement && generated <= work && peak <= 4096*1024*1024 &&
       verified <= 120000000000 && replay <= 120000000000 )) || die 'budget mismatch'
    member producer.json discovery
    member discovery.json fixed_bank
    [[ $(field discovery.json 'restored solves passes growth projections shapes cuts exchanges early_attempted branch_percent branch_recalled interrupted_round') == \
       "$(tab true 1 0 0 0 0 0 0 false 100 0 false)" ]] || die 'expected one root fit without pricing or prefix reuse'
    [[ $(field fixed_bank.json 'ready started target') == "$(tab true true "$target")" ]] || die 'no fixed-bank search'
    search=$(field discovery.json "$report")
    fixed=$(field fixed_bank.json "$frozen")
    read -r start rows columns initial discarded separated excluded sampled scan pins full first <<<"$fixed"
    read -r bw repairs survivors compact proved status <<<"$(field discovery.json 'branch_work branch_repairs survivors branch_compact branch_proved status')"
    (( bw > 0 && bw <= improvement && excluded == repairs && sampled <= excluded && sampled <= 64 &&
       scan <= bw && initial <= rows )) || die 'inconsistent search accounting'
    [[ $status == limited || $status == verified || $status == unchanged ]] || die 'failed or rejected search'
    if [[ $proved == true ]]; then (( lb == target+1 )) || die 'unverified split gain'; fi
    if [[ $bank == full ]]; then
        [[ $compact == false && $full == "$first" && $initial == "$rows" && $separated == 0 ]] || die 'full bank changed'
    else
        [[ $compact == true ]] && (( separated == excluded + survivors )) || die 'inconsistent compact separation'
    fi
    sed -n 's/^.*"excluded_sha256":\[\([^]]*\)\].*$/\1/p' fixed_bank.json | tr ',' '\n' | tr -d '"' | \
        awk 'NF{if(length!=64 || /[^0-9a-f]/)exit 1;print}' | sort -u >excluded.txt
    (( $(wc -l <excluded.txt) == sampled )) || die 'duplicate or missing excluded assignments'
    tab "$target" "$rows" "$columns" "$full" "$initial" "$first" "$(field discovery.json 'start_pass startup_work restore_fit_work pivots last_pack_n last_pack_d')" >start.tsv
    if [[ $arm == strong ]]; then
        member discovery.json strong
        trials=$(field strong.json "$strong")
    else
        trials=$(tab - - - - - - -)
    fi
    rates=$(awk -v n="$excluded" -v b="$bw" -v t="$((generated+verified))" \
        'BEGIN{printf "%.9f\t%.9f",1e9*n/b,1e9*n/t}')
    tab "$arm" "$bank" "$work" "$proof" "$checkpoint" "$checked" "$cost_data" "$replay" "$search" "$fixed" "$trials" "$rates" >result.tsv
)
check_arm ordinary
check_arm strong
cmp ordinary/start.tsv strong/start.tsv
shared=$(comm -12 ordinary/excluded.txt strong/excluded.txt | wc -l)
{
    printf '%s\n' "arm bank work_cap prior_proof_sha256 checkpoint_sha256 $identity $cost replay_work $report $frozen $strong excluded_per_billion_branch excluded_per_billion_total shared_sample" | tr ' ' '\t'
    for arm in ordinary strong; do tab "$(cat "$arm/result.tsv")" "$shared"; done
} >summary.tmp
mv summary.tmp summary.tsv
sha256sum -- trial.sha256 summary.tsv {ordinary,strong}/{start.tsv,result.tsv,excluded.txt} >pair.sha256
