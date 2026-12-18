#!/usr/bin/env bash
# Run a matched pair from a frozen native certificate + discovery checkpoint.
# Usage: benchmark-r12-branch.sh BINARY PARENT OUTPUT MODE WORK [CPU1 CPU2]
# MODE operands compares early challenger with and without new operands.
# MODE prefix compares ordinary and strong splits on a late prefix.
# MODE combined adds strong splits to early challenger with operands.
# For each arm, replay/ contains only the source and proof. summary.tsv lists
# independent endpoints and costs alongside separately logged search counters.
# The paired work ceiling is not a claim that both arms exhausted that ceiling.
#
# Reproduce the four d10 pairs with R11, W, L and D set to the activation
# archive, adaptive archive, native binary and a fresh destination directory.
#   driver=publication/benchmark-r12-branch.sh
#   "$driver" "$L" "$W/flip10/run"                 "$D/flip10"   operands 48000000000 13 15
#   "$driver" "$L" "$R11/persistence/prefix-large/s2/run" "$D/prefix" prefix 24000000000 13 15
#   "$driver" "$L" "$R11/harvest/held10/run"       "$D/held10"   operands 20000000000 13 15
#   "$driver" "$L" "$D/flip10/operands/run"        "$D/combined" combined 48000000000 13 15
set -euo pipefail
export LC_ALL=C
(( $# == 5 || $# == 7 )) || { echo "usage: $0 BINARY PARENT OUTPUT {operands|prefix|combined} WORK [CPU1 CPU2]" >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
binary=$(realpath -e -- "$1")
parent=$(realpath -e -- "$2")
out=$(realpath -m -- "$3")
mode=$4
work=$5
[[ -x $binary && $work =~ ^[1-9][0-9]*$ ]] || exit 2
if (( $# == 7 )); then [[ $6 =~ ^[0-9]+$ && $7 =~ ^[0-9]+$ && $6 != "$7" ]] || exit 2; fi
shared=(--branch-bank compact --work "$work" --verify-work 120000000000 --seconds 600 --memory-mib 4096)
case $mode in
  prefix) shared+=(--branch-percent 100 --revalidate --branch-scale 64 --basis-reuse siblings --prefix large); treatment=strong ;;
  operands) shared+=(--branch-percent 40 --early-challenger); treatment=operands ;;
  combined) shared+=(--branch-percent 40 --early-challenger --operands); treatment=strong ;;
  *) echo "Invalid mode $mode" >&2; exit 2 ;;
esac
mkdir -- "$out"
printf '%q ' "$(realpath -e -- "$0")" "$binary" "$parent" "$out" "${@:4}" >"$out/pair.cmd"
printf '\n' >>"$out/pair.cmd"
mkdir "$out/seed"
cp -- "$parent"/{source.pb,proof.txt,discovery.bin} "$out/seed/"
cd "$out"
sha256sum "$binary" seed/{source.pb,proof.txt,discovery.bin} >inputs.sha256
run_pair_arm() (
    local name=$1 cpu=$2 status=0
    shift 2
    local -a native=()
    if [[ -n $cpu ]]; then native+=(taskset -c "$cpu"); fi
    native+=(env PATH=/nonexistent "$binary")
    mkdir "$name"
    cd "$name"
    local -a produce=("${native[@]}" certify --resume "$out/seed" --out "$PWD/run" "${shared[@]}" "$@")
    printf '%q ' "${produce[@]}" >producer.cmd
    "${produce[@]}" >producer.json 2>stderr || status=$?
    printf '%s\n' "$status" >producer.exit
    (( status == 0 || status == 3 )) || { cat stderr >&2; exit 1; }
    cmp producer.json run/RESULT.json
    mkdir replay
    cp run/{proof.txt,source.pb} replay/
    local -a verify=("${native[@]}" verify --certificate "$PWD/replay" --verify-work 120000000000 --seconds 600 --memory-mib 4096)
    printf '%q ' "${verify[@]}" >check.cmd
    "${verify[@]}" >checked.json 2>check.stderr
    sha256sum run/* replay/* producer.json checked.json >files.sha256
)
run_pair_arm control "${6:-}" &
first=$!
run_pair_arm "$treatment" "${7:-}" "--$treatment" &
second=$!
failed=0
wait "$first" || failed=1
wait "$second" || failed=1
(( !failed )) || exit 1
sha256sum --check inputs.sha256

# Compare independent proofs and identical parent, observations, reference and
# work budget. All discovery counters belong to the producer, never to verify.
scalar_fields() {
    awk -v keys="$1" -f "$here/bench-json.awk" "$2"
}
member_object() {
    awk -v name="$1" -f "$here/benchmark-banks.object.awk" "$2" >"$1.json"
}
digest_file() {
    sha256sum -- "$1" | cut -d' ' -f1
}
identity='verified proof_version lower_available upper_available ua_available globally_optimal lower_bound upper_bound actual_ua gap observations_sha256 reference_sha256 source_sha256 proof_sha256'
costs='starter_lower work certify_work improvement_work verify_work elapsed_ns peak_bytes'
discovery='status restored start_pass passes startup_work state_rows first_pack_n first_pack_d last_pack_n last_pack_d last_residue'
discovery+=' early_attempted early_limited early_proved early_work early_nodes early_repairs early_point_work early_gain_work early_gain_lower'
discovery+=' guard_work guard_added pairs triples wedges survivor_hits branch_percent branch_work branch_nodes branch_leaves branch_pivots branch_repairs survivors'
discovery+=' checkpoint_current checkpoint_nodes checkpoint_leaves checkpoint_bytes checkpoint_advanced reused_splits reused_leaves checkpoint_saturated checkpoint_truncated branch_timeout branch_proved'
operands='parents mutations near_kept survivor_wedges integer_kept edited_pairs challengers neighbor_attempts neighbors repaired neighborhood_work'
strong='candidates trials trial_pivots trial_work trial_closed retained_closed changed_splits'
expected=$(awk '$1=="d10"{print $7,$8}' "$here/../docs/atg/horizons_intervals.tsv")
audit_arm() (
    local arm=$1
    cd "$arm"
    sha256sum -c --quiet files.sha256
    cmp ../seed/source.pb replay/source.pb
    cmp run/proof.txt replay/proof.txt
    cmp producer.json run/RESULT.json
    produced=$(scalar_fields "$identity" producer.json)
    checked=$(scalar_fields "$identity" checked.json)
    [[ $produced == "$checked" && $(scalar_fields status checked.json) == verified ]]
    read -r ok version has_lower has_upper has_ua optimal lb ub ua gap obs ref src proof <<<"$checked"
    replay_work=$(scalar_fields verify_work checked.json)
    [[ $ok == true && $has_lower == true && $has_upper == true && $has_ua == true && $ua == 0 ]]
    [[ "$obs $ref" == "$expected" && $src == "$(digest_file replay/source.pb)" && $proof == "$(digest_file replay/proof.txt)" ]]
    prior=$(scalar_fields prior_proof_sha256 producer.json)
    [[ $prior == "$(digest_file ../seed/proof.txt)" ]]
    cost=$(scalar_fields "$costs" producer.json)
    read -r starter used cert improvement charged elapsed peak <<<"$cost"
    (( lb >= starter && ub >= lb && ub-lb == gap && replay_work <= 120000000000 && charged <= 120000000000 ))
    (( used == cert+improvement && used <= work && peak <= 4096*1024*1024 ))
    member_object discovery producer.json
    progress=$(scalar_fields "$discovery" discovery.json)
    [[ $(scalar_fields restored discovery.json) == true ]]
    if [[ $mode == prefix ]]; then
        [[ $(scalar_fields branch_percent discovery.json) == 100 ]]
        prefix_fields=$(scalar_fields 'initial_splits initial_leaves checkpoint_open' discovery.json)
    else
        [[ $(scalar_fields branch_percent discovery.json) == 40 ]]
        prefix_fields=$'-\t-\t-'
    fi
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s' "$mode" "$arm" "$checked" "$replay_work" "$cost" "$progress" "$prefix_fields"
    for group in operands strong; do
        if [[ $arm == "$group" || ( $group == operands && $mode == combined ) ]]; then
            member_object "$group" discovery.json
            data=$(scalar_fields "${!group}" "$group.json")
            printf '\t%s' "$data"
        else
            for field in ${!group}; do printf '\t-'; done
        fi
    done
    printf '\t%s\t%s\t%s\n' "$work" "$prior" "$(digest_file ../seed/discovery.bin)"
)
{
    printf '%s\n' "mode arm $identity replay_work $costs $discovery initial_splits initial_leaves checkpoint_open $operands $strong work_cap prior_proof_sha256 prior_checkpoint_sha256" | tr ' ' '\t'
    audit_arm control
    audit_arm "$treatment"
} >summary.tmp
mv summary.tmp summary.tsv
sha256sum pair.cmd inputs.sha256 control/files.sha256 "$treatment/files.sha256" summary.tsv >pair.sha256
