#!/usr/bin/env bash
# Post hoc continuation. Replace the tail after the first integer stall
# with one ordinary portfolio call at the observed remaining work.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 4 )) || die 'usage: benchmark-r17-switch.sh BIN COLD_DIRECTORY CASE NEW_DIRECTORY'
bin=$(realpath -e -- "$1")
id=$3
[[ $id == d1 || $id == d3 || $id == d4 ]] || die 'expected a wide case'
src=$(realpath -e -- "$2/$id")
mkdir -- "$4"
cd -- "$4"
(cd "$src" && checksums | cmp - SHA256SUMS)
[[ $(digest "$bin") == "$(cut -f3 "$src/request.tsv")" ]] || die 'different binary'
"$here/benchmark-r17-release-stages.sh" "$src" > stages.tsv
# Compare against the actual cold tail. All prior attempts, including
# pilot and guidance costs, are charged to the alternative as well.
read -r step low work checks end full verify trial < <(awk -F '\t' '
    $3=="bounded" && $4~/^[1-9][0-9]*$/ && $6=="true" && $11==0 && $13=="false" {
        print $4,$9,$16,$17,$25,$19,$20,$2; exit
    }' stages.tsv)
seed=$src/solution/step-$step
cap=$((full-work))
[[ $cap -gt 0 ]] || die 'no remainder'
sha256sum -- "$bin" "$seed"/{proof.txt,source.pb,RESULT.json,discovery.bin} > inputs.sha256
read -r prior tree literal parent obs ref < <(fields "$seed/RESULT.json" \
    'lower_bound upper_bound source_sha256 proof_sha256 observations_sha256 reference_sha256')
[[ $prior == "$low" && $parent == "$(digest "$seed/proof.txt")" ]] || die 'missing parent'
read -r _ _ _ _ _ target _ _ named reference < <(row "$here/benchmark-r17-release.tsv" "$id")
[[ $obs == "$named" && $ref == "$reference" && $tree == "$target" ]] || die 'identity mismatch'
limits=(--verify-work "$((120000000000-checks))" --seconds 1200 --memory-mib 8192)
run() {
    local phase=$1 code=0
    shift
    printf '%q ' env -i PATH=/nonexistent LC_ALL=C "$bin" "$@" > "$phase.cmd"
    env -i PATH=/nonexistent LC_ALL=C "$bin" "$@" > "$phase.json" 2> "$phase.err" || code=$?
    echo "$code" > "$phase.rc"
    [[ $code == 0 || ( $phase == producer && $code == 3 ) ]] || die "$phase failed"
}
run producer certify --resume "$seed" --out "$PWD/run" --portfolios --branch-percent 0 \
    --work "$cap" "${limits[@]}"
cmp run/RESULT.json producer.json
mkdir replay
cp run/{source.pb,proof.txt} replay/
run checked verify --certificate "$PWD/replay" "${limits[@]}"
sha256sum --quiet -c inputs.sha256
keys='verified lower_bound upper_bound source_sha256 proof_sha256 observations_sha256 reference_sha256'
[[ $(fields producer.json "$keys") == "$(fields checked.json "$keys")" ]] || die 'different replay'
read -r yes lb ub witness proof seen fixed < <(fields checked.json "$keys")
[[ $yes == true && $lb -ge $low && $tree == "$ub" && $literal == "$witness" &&
   $obs == "$seen" && $ref == "$fixed" && $proof == "$(digest replay/proof.txt)" &&
   $(fields producer.json prior_proof_sha256) == "$parent" ]] || die 'lineage mismatch'
read -r cost meter ns < <(fields producer.json 'work verify_work elapsed_ns')
(( cost <= cap && meter + checks <= 120000000000 )) || die 'budget exceeded'
awk -v name=discovery -f "$here/benchmark-banks.object.awk" producer.json > discovery.json
read -r restored passes startup rows < <(fields discovery.json 'restored passes startup_work state_rows')
tab case trial step lower_before cold_lower switch_lower prefix_work cap cold_work switch_work cold_verify switch_verify \
    replay_work restored passes startup_work rows switch_ns state_sha256 proof_sha256 > result.tsv
tab "$id" "$trial" "$step" "$low" "$end" "$lb" "$work" "$cap" "$full" "$((work+cost))" "$verify" \
    "$((checks+meter))" "$(fields checked.json verify_work)" "$restored" "$passes" "$startup" "$rows" "$ns" \
    "$(digest "$seed/discovery.bin")" "$proof" >> result.tsv
checksums > SHA256SUMS
cat result.tsv
