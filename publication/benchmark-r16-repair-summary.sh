#!/usr/bin/env bash
# Validate a saved native comparison and emit four per-policy observations.
set -euo pipefail
export LC_ALL=C
(( $# == 1 )) || exit 2
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
cd "$1"
sha256sum --quiet -c files.sha256 inputs.sha256
cmp run/RESULT.json producer.json
cmp seed/source.pb replay/source.pb
cmp run/proof.txt replay/proof.txt
cmp seed/discovery.bin run/discovery.bin
field() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
member() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1" >"$2.json"; }
hash() { sha256sum -- "$1" | cut -d' ' -f1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
die() { echo "$PWD $*" >&2; exit 1; }
identity='verified proof_version lower_bound upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 proof_sha256'
parent=$(field parent.json "$identity")
read -r ok version target upper ua obs ref source proof <<<"$parent"
[[ $ok == true && $source == "$(hash seed/source.pb)" && $proof == "$(hash seed/proof.txt)" ]] || die 'invalid parent'
checkpoint=$(hash seed/discovery.bin)
checked=$(field checked.json "$identity")
read -r good v lb ub root o r s p <<<"$checked"
[[ $good == true && $root == "$ua" && $o == "$obs" && $r == "$ref" && $s == "$source" &&
   $p == "$(hash replay/proof.txt)" && $ub == "$upper" && $lb -ge $target &&
   $checked == "$(field producer.json "$identity")" ]] || die 'independent replay mismatch'
[[ $(field producer.json 'starter_lower prior_proof_sha256') == "$(tab "$target" "$proof")" ]] || die 'wrong parent'
cost='work verify_work elapsed_ns peak_bytes certify_work improvement_work'
cost_data=$(field producer.json "$cost")
read -r generated verified elapsed peak cert improvement <<<"$cost_data"
cap=$(awk '{for(i=1;i<NF;i++)if($i=="--work")print $(i+1)}' producer.cmd)
limit=$(awk '{for(i=1;i<NF;i++)if($i=="--split-work")print $(i+1)}' producer.cmd)
[[ $cap =~ ^[1-9][0-9]*$ && $limit =~ ^[1-9][0-9]*$ ]] || die 'missing work caps'
(( generated == cert + improvement && generated <= cap && verified <= 120000000000 &&
   peak <= 4096*1024*1024 )) || die 'incorrect total work or memory'
member producer.json discovery
member discovery.json fixed_bank
member discovery.json comparison
member comparison.json arms
[[ $(field discovery.json 'restored solves passes growth projections shapes cuts exchanges early_attempted branch_percent branch_recalled interrupted_round') == \
   "$(tab true 1 0 0 0 0 0 0 false 100 0 false)" ]] || die 'expected one root fit without pricing or prefix reuse'
[[ $(field fixed_bank.json 'ready started target') == "$(tab true true "$target")" ]] || die 'no fixed-bank search'
frozen='rows columns initial_rows discarded_prefix_bytes full_sha256 initial_sha256'
fixed=$(field fixed_bank.json "$frozen")
read -r rows columns initial discarded full first <<<"$fixed"
common='startup_work state_work pivots last_pack_n last_pack_d branch_compact'
startup=$(field discovery.json "$common")
read -r restore state pivots n d compact <<<"$startup"
panel='attempted winner total_work branch_limit check_limit nodes_limit pivot_limit scratch_limit copy_work'
settings=$(field comparison.json "$panel")
read -r attempted winner total branch_limit check_limit nodes_limit pivot_limit scratch_limit copied <<<"$settings"
[[ $compact == true && $(field fixed_bank.json mode) == comparison ]] &&
    (( attempted == 4 && restore + total <= improvement && branch_limit == limit )) || die 'incomplete panel or mismatched work cap'
header='started limited timed_out initial_rows rows work check_work pin_work elapsed_ns solves tree_solves tree_nodes leaves pivots root_trials root_overrides candidates trials trial_work trial_pivots trial_closed retained_closed changed_splits separated excluded repairs violations separation_work sampled survived candidate verified lower bytes initial_sha256'
repair='cumulative_trials trial_limit revalidate offered reused_splits reused_leaves revalidated_leaves discarded_leaves replayed_leaf_work checkpoint_write_work proof_leaves mapping_work active_sum first_hit_sum events_recorded admitted selection_work'
printf '%s\n' "arm $header root_column root_cut proof_sha256 survivor_sha256 excluded_sha256 excluded_per_billion_branch peak_bytes $repair trial_fraction final_fraction" | tr ' ' '\t' >summary.tmp
printf '%s\n' 'arm event total_rows active first_hit violations cumulative_work cumulative_trial_work fresh_leaves replayed_leaves active_fraction first_hit_fraction tested_fraction admitted' | tr ' ' '\t' >events.tmp
best=none
sum=0
copies=0
for arm in all first light diverse; do
    member arms.json "$arm"
    report=$arm.json
    result=$(field "$report" "$header")
    scratch=$(field "$report" peak_bytes)
    read -r started limited timeout irows active work check pin ns solves tree nodes leaves iter rt ro candidates trials tw tp tc kept changed separated excluded repairs violations scan sampled survived candidate valid lower bytes init <<<"$result"
    [[ $started == true && $timeout == false && $init == "$first" ]] || die "$arm not matched"
    (( irows == initial && active >= initial && active <= rows && work > 0 && work <= branch_limit &&
       check <= check_limit && pin <= work && solves <= nodes_limit && iter <= pivot_limit &&
       tree == solves - trials && nodes == tree + kept && rt <= trials && ro <= changed &&
       tw <= work && tp <= iter && tc <= trials && kept <= tc &&
       repairs == excluded && scan <= work && scratch <= scratch_limit && scratch <= peak )) || die "$arm counters"
    if (( sampled != (excluded < 64 ? excluded : 64) )); then
        [[ $limited == true ]] && (( excluded <= 64 && sampled + 1 == excluded )) || die "$arm missing samples"
    fi
    extra=$(field "$report" "$repair")
    read -r cum allowance replay offered rs rl revalidated discarded rw ww written mw asum hsum recorded admitted sw <<<"$extra"
    [[ $cum == true ]] && (( allowance == branch_limit / 3 && tw <= allowance )) || die "$arm trial cap"
    # The compact mask is both written and mapped, but charged once.
    [[ $replay == true ]] && (( revalidated == rl && offered >= rl &&
        rw + ww <= work && rw + mw <= work )) || die "$arm revalidation"
    (( sw + scan <= work && admitted >= repairs && admitted <= violations &&
       admitted <= rows - initial )) || die "$arm admissions"
    case "$arm" in
      all) (( admitted == violations && !sw )) || die 'all' ;;
      first) (( admitted == repairs && !sw )) || die 'first' ;;
      light) (( admitted == repairs )) || die 'light' ;;
      diverse) (( admitted <= 4 * repairs )) || die 'diverse' ;;
    esac
    survivors=0
    if [[ $survived == true ]]; then survivors=1; fi
    (( separated == excluded + survivors && recorded == (excluded < 16 ? excluded : 16) &&
       asum + hsum <= rows * excluded && hsum >= excluded && asum >= initial * excluded )) || die "$arm separation"
    # The array contains bounded integer diagnostics in native field order.
    # Each first hit is relative to the omitted rows, in physical order.
    awk -v arm="$arm" -v n="$recorded" -v count="$excluded" -v rows="$rows" -v initial="$initial" \
        -v final="$active" -v total="$work" -v trials="$tw" -v asum="$asum" -v hsum="$hsum" \
        -v admitted="$admitted" -v violations="$violations" '
      BEGIN{OFS="\t"}
      {
        if(!sub(/^.*"rejections":\[/,"") || !sub(/\].*$/,"")) exit 1
        if(!length) {if(n) exit 1; next}
        gsub(/[{}]/,"")
        if(split($0,a,",")!=8*n)exit 1
        split("active first_hit violations work trial_work leaves replayed admitted",keys," ")
        for(i=0;i<n;i++) {
          for(j=1;j<=8;j++) {
            if(index(a[8*i+j],sprintf("%c%s%c:",34,keys[j],34))!=1)exit 1
            split(a[8*i+j],pair,":");v[j]=pair[2]+0
          }
          if(v[1]<initial || v[1]>final || v[2]<1 || v[1]+v[2]>rows || v[3]<1 ||
             v[1]+v[3]>rows || v[4]>total || v[5]>trials || v[5]>v[4] ||
             v[8]<1 || v[8]>v[3] || (arm=="all" && v[8]!=v[3]) ||
             (arm=="diverse" && v[8]>4) || ((arm=="first" || arm=="light") && v[8]!=1) ||
             (i && (v[4]<=previous || v[5]<spent || v[1]<after))) exit 1
          previous=v[4]; spent=v[5]; after=v[1]+v[8]; active+=v[1]; hit+=v[2]
          selected+=v[8]; found+=v[3]
          print arm,i+1,rows,v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[1]/rows,v[2]/(rows-v[1]),(v[1]+v[2])/rows,v[8]
        }
        if(n==count && (active!=asum || hit!=hsum || selected!=admitted || found!=violations))exit 1
      }' "$report" >>events.tmp || die "$arm rejection trace"
    column=-; cut=-; digest=-; survivor=-; excluded_digest=-
    if grep -q '"root_column":' "$report"; then read -r column cut <<<"$(field "$report" 'root_column root_cut')"; fi
    if [[ $survived == true ]]; then
        if grep -q '"survivor_sha256":' "$report"; then survivor=$(field "$report" survivor_sha256)
        else [[ $limited == true ]] || die "$arm missing survivor digest"; fi
    fi
    if (( sampled )); then
        if grep -q '"excluded_sha256":' "$report"; then excluded_digest=$(field "$report" excluded_sha256)
        else [[ $limited == true ]] || die "$arm missing sample digest"; fi
    fi
    if [[ $valid == true ]]; then
        digest=$(field "$report" proof_sha256)
        [[ $candidate == true && $survived == false ]] && (( lower == target + 1 && bytes && check >= bytes && written && written <= leaves + rl )) || die "$arm unverified gain"
        if [[ $best == none ]] || (( work + check < best_cost )); then
            best=$arm
            best_cost=$((work + check))
            best_hash=$digest
            best_bytes=$bytes
            copies=$((copies + bytes))
        fi
    else
        (( lower == target )) && [[ $candidate == false || $limited == true ]] || die "$arm unverified candidate"
    fi
    sum=$((sum + work + check))
    rate=$(awk -v n="$excluded" -v w="$work" 'BEGIN{printf "%.9f",1e9*n/w}')
    fractions=$(awk -v tw="$tw" -v w="$work" -v a="$active" -v n="$rows" 'BEGIN{printf "%.9f\t%.9f",tw/w,a/n}')
    tab "$arm" "$result" "$column" "$cut" "$digest" "$survivor" "$excluded_digest" "$rate" "$scratch" "$extra" "$fractions" >>summary.tmp
done
(( copies == copied && sum + copied == total )) && [[ $winner == "$best" ]] || die 'incorrect winner or total'
if [[ $best == none ]]; then
    [[ $p == "$proof" && $lb == "$target" ]] || die 'changed prior without a verified proof'
else
    [[ $p == "$best_hash" ]] && (( lb == target + 1 && best_bytes == $(wc -c <replay/proof.txt) )) || die 'published the wrong proof'
fi
printf '%s\n' "prior_proof_sha256 checkpoint_sha256 target $identity $cost replay_work $frozen $common $panel" | tr ' ' '\t' >panel.tmp
tab "$proof" "$checkpoint" "$target" "$checked" "$cost_data" "$(field checked.json verify_work)" "$fixed" "$startup" "$settings" >>panel.tmp
mv panel.tmp panel.tsv
mv summary.tmp summary.tsv
mv events.tmp events.tsv
sha256sum -- files.sha256 panel.tsv summary.tsv events.tsv >result.sha256
