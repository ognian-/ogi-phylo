#!/usr/bin/env bash
# Audit only the assisted historical control after independent replay.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || exit 2
seed=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
cd "$2"
sha256sum --quiet -c inputs.sha256 files.sha256
cmp run/RESULT.json producer.json
cmp "$seed/discovery.bin" run/discovery.bin
cmp "$seed/source.pb" replay/source.pb
cmp run/proof.txt replay/proof.txt
field() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
member() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1" >"$2.json"; }
hash() { sha256sum -- "$1" | cut -d' ' -f1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
member producer.json discovery
member discovery.json fixed_bank
identity='verified proof_sha256 proof_version lower_bound upper_bound observations_sha256 reference_sha256'
cost='work verify_work certify_work improvement_work'
search='status startup_work branch_work branch_nodes branch_leaves branch_pivots branch_proved branch_timeout survivors limited branch_repairs branch_violations'
trials='candidates trials trial_pivots trial_work trial_closed retained_closed changed_splits'
fixed='target rows columns initial_rows full_sha256 initial_sha256 excluded separated'
identity_row=$(field checked.json "$identity")
[[ $identity_row == "$(field producer.json "$identity")" ]]
read -r ok digest version lb ub obs ref <<<"$identity_row"
[[ $ok == true && $digest == "$(hash replay/proof.txt)" && $ub == 629 ]]
[[ "$obs $ref" == "$(awk '$1=="d10"{print $7,$8}' "$here/../docs/atg/horizons_intervals.tsv")" ]]
prior=$(hash "$seed/proof.txt")
[[ $(field producer.json 'starter_lower prior_proof_sha256') == "$(tab 627 "$prior")" ]]
[[ $(field discovery.json 'restored solves passes growth branch_percent branch_recalled') == "$(tab true 1 0 0 100 0)" ]]
[[ $(field fixed_bank.json 'ready started') == "$(tab true true)" ]]
cost_row=$(field producer.json "$cost")
search_row=$(field discovery.json "$search")
if grep -q ' --strong ' producer.cmd; then
    member discovery.json strong
    policy=deep_reuse
    trial_row=$(field strong.json "$trials")
else
    policy=ordinary
    trial_row=$(tab 0 0 0 0 0 0 0)
    if grep -q '"strong":' discovery.json; then exit 1; fi
fi
matrix_row=$(field fixed_bank.json "$fixed")
read -r work verify cert extra <<<"$cost_row"
read -r status startup branch nodes leaves pivots proved timeout survivors limited repairs violations <<<"$search_row"
read -r candidates tests tp tw closed retained changed <<<"$trial_row"
read -r target rows columns initial full first excluded separated <<<"$matrix_row"
[[ $target == 627 && $rows == 2835 && $columns == 1441 ]]
if grep -q ' --branch-bank compact ' producer.cmd; then
    bank=compact
    [[ $(field discovery.json branch_compact) == true && $initial -lt $rows ]]
    (( repairs == excluded && excluded + survivors == separated ))
else
    bank=full
    [[ $(field discovery.json branch_compact) == false && $initial == "$rows" && $full == "$first" && $separated == 0 ]]
fi
[[ $timeout == false && ( $status == verified || $status == limited || $status == unchanged ) ]]
(( work == cert + extra && work <= 240000000000 && verify <= 120000000000 && startup + branch <= extra &&
   branch > 0 && branch <= 64000000000 && tests <= nodes && tw <= branch && tp <= pivots &&
   closed <= tests && retained <= leaves && retained <= closed ))
[[ $policy == ordinary || $tests -gt 0 ]]
if [[ $proved == true ]]; then
    [[ $version == 6 && $lb == 628 ]]
    written=$(awk '$1=="topology_certify_hybrid" && $4=="kind=leaf"{n++} END{print 0+n}' replay/proof.txt)
    (( written > 0 && written <= leaves ))
else
    [[ $version == 5 && $lb == 627 && $digest == "$prior" ]]
fi
printf '%s\n' "bank policy prior_proof_sha256 $identity $cost replay_work $search $trials $fixed" | tr ' ' '\t' >extended.tmp
tab "$bank" "$policy" "$prior" "$identity_row" "$cost_row" "$(field checked.json verify_work)" "$search_row" "$trial_row" "$matrix_row" >>extended.tmp
mv extended.tmp extended.tsv
sha256sum -- files.sha256 extended.tsv >result.sha256
