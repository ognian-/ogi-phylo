#!/usr/bin/env bash
# Four d10 starts. Only the restore share varies within each pair. The two
# row ranking policies own different pass-80 banks over the same proof.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 3 )) || die 'usage: benchmark-r18-restore.sh BIN R17_ARCHIVE NEW_DIR'
bin=$(realpath -e -- "$1")
base=$(realpath -e -- "$2")
bin_sha=$(digest "$bin")
proof_pin=1d145bdc91bb97641df87eab05fb67b564b8d0d0fd0e0bd42386774fe82b165a
tree_pin=660fbf035ced3cd39d7591e670238a59fd25236217a2cb8da5a2f3c3291260dc
read -r _ _ _ _ _ tree _ _ obs ref < <(row "$here/benchmark-r17-release.tsv" d10)
work=48000000000
verify=120000000000
mkdir -- "$3"
cd -- "$3"
printf '%s\n' "$bin_sha" > binary.sha256
awk '/Cpus_allowed_list/ {print $2}' /proc/self/status > affinity
tab policy restore_percent cap work verify_work replay_work elapsed_ns peak_bytes \
    restore_remaining restore_limit restore_work restore_ns restore_limited state_work startup_work restore_fit_work \
    restored start_pass passes state_rows pack_n pack_d lower upper matches_r17 parent_state_sha256 state_sha256 proof_sha256 > result.tsv

trial() (
    local arm=$1 share=$2 parent="$base/next-$1/2/run" pin
    local -a flags=()
    case $arm in
      ordinary) pin=d3dcae8753def2a64bd32e570359621cfa602274fe6cb0baca3ce1500fc86e5a ;;
      participation) pin=600c7d4693e720248fa416eb6b3450cf871bcb6f9f69b060c4f8a0939c78ec4e
                     flags+=(--operand-reserve 2) ;;
      *) die 'unknown arm' ;;
    esac
    if (( share )); then flags+=(--restore-percent "$share"); fi
    mkdir "$arm-$share"
    cd "$arm-$share"
    [[ $(digest "$bin") == "$bin_sha" && $(digest "$parent/proof.txt") == "$proof_pin" &&
       $(digest "$parent/source.pb") == "$tree_pin" && $(digest "$parent/discovery.bin") == "$pin" &&
       ! -e $parent/plan.txt && ! -e $parent/witness.pb ]] || die 'input pin mismatch'
    sha256sum -- "$bin" "$parent"/{source.pb,proof.txt,discovery.bin} > inputs.sha256
    cmd=("$bin" certify --resume "$parent" --out "$PWD/run" --operands --stagger-widths
         --pilot-rounds 16 --branch-percent 0 --work "$work" --verify-work "$verify"
         --seconds 750 --memory-mib 8192 "${flags[@]}")
    printf '%q ' env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > command
    rc=0
    env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > result.json 2> stderr || rc=$?
    echo "$rc" > producer.rc
    [[ $rc == 0 || $rc == 3 ]] || die "$arm/$share producer failed"
    cmp result.json run/RESULT.json

    mkdir replay
    cp run/{source.pb,proof.txt} replay/
    env -i PATH=/nonexistent LC_ALL=C "$bin" verify --certificate replay --verify-work "$verify" \
        --seconds 900 --memory-mib 8192 > checked.json
    sha256sum --quiet -c inputs.sha256
    [[ $(fields result.json prior_proof_sha256) == "$proof_pin" ]] || die 'parent mismatch'
    keys='verified lower_bound upper_bound source_sha256 proof_sha256 observations_sha256 reference_sha256'
    [[ $(fields result.json "$keys") == "$(fields checked.json "$keys")" ]] || die 'replay mismatch'
    read -r yes lb ub wit proof seen fixed < <(fields checked.json "$keys")
    [[ $yes == true && $lb -ge 619 && $lb -le $tree && $tree == "$ub" &&
       $tree_pin == "$wit" && $obs == "$seen" && $ref == "$fixed" &&
       $proof == "$(digest replay/proof.txt)" ]] || die 'identity mismatch'

    awk -v name=discovery -f "$here/benchmark-banks.object.awk" result.json > stats.json
    read -r paid checks ns peak < <(fields result.json 'work verify_work elapsed_ns peak_bytes')
    replay=$(fields checked.json verify_work)
    read -r pct left cap load elapsed limited state startup fit < <(fields stats.json \
      'restore_percent restore_remaining restore_limit restore_work restore_ns restore_limited state_work startup_work restore_fit_work')
    read -r kept start passes rows n d < <(fields stats.json \
      'restored start_pass passes state_rows last_pack_n last_pack_d')
    [[ $(fields stats.json 'restore_policy checkpointed interrupted_round branch_work') == \
       "$(tab full true false 0)" && $passes == 16 && $pct == "$share" ]] || die 'incomplete treatment'
    (( paid <= work && checks <= verify && replay <= verify && left <= work &&
       cap == (share ? left*share/100 : left/3) && load > 0 && load <= cap && load <= state &&
       state <= paid && elapsed <= ns && d > 0 )) || die 'invalid meter totals'
    state_pin=$(digest run/discovery.bin)
    match=neither
    for target in 48000000000 120000000000; do
        ref_state=$(awk -v arm="$arm" -v cap="$target" '$1==arm && $3==cap {print $14}' "$here/R17-restore.tsv")
        [[ $ref_state =~ ^[0-9a-f]{64}$ ]] || die 'missing R17 checkpoint pin'
        if [[ $state_pin == "$ref_state" ]]; then
            if [[ $target == 48000000000 ]]; then match=pass16; else match=pass96; fi
        fi
    done
    tab "$arm" "$share" "$work" "$paid" "$checks" "$replay" "$ns" "$peak" "$left" "$cap" \
        "$load" "$elapsed" "$limited" "$state" "$startup" "$fit" "$kept" "$start" "$passes" \
        "$rows" "$n" "$d" "$lb" "$ub" "$match" "$pin" "$state_pin" "$proof" > result.tsv
    checksums > SHA256SUMS
    cat result.tsv
)

for share in 50 0; do
    for policy in ordinary participation; do
        trial "$policy" "$share" | tee -a result.tsv
    done
done
checksums > SHA256SUMS
