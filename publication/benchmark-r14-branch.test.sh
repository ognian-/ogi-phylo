#!/usr/bin/env bash
# A positive split fixture, policy equivalence and finite-budget checks.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo 'usage: benchmark-r14-branch.test.sh LARCH3 NEW_WORK_DIRECTORY' >&2; exit 2; }
binary=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
mkdir -- "$2"
cd "$2"
cmake -DLARCH3="$binary" -DTEST_DIR="$PWD" -P "$here/../tests/topology_certify/production_branch.cmake"
cd branch-*
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
member() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1" >"$2.json"; }
reject() {
    local rc=0
    env PATH=/nonexistent "$binary" certify --out bad "$@" >bad.json 2>bad.err || rc=$?
    [[ $rc == 2 && ! -e bad ]]
}
mkdir -p panel/seed
cp relaxed/{proof.txt,source.pb} certificate/discovery.bin panel/seed/
cd panel
cp ../star.pb .
reject --source star.pb --compare-splits
reject --resume seed --compare-splits --strong
reject --resume seed --compare-splits --root-trials
reject --resume seed --compare-splits --resolve-children
reject --resume seed --compare-splits --basis-reuse measure
reject --resume seed --compare-splits --branch-percent 40
reject --resume seed --compare-splits --operands
reject --resume seed --compare-splits --split-work 0
reject --resume seed --fixed-bank --resolve-children
reject --resume seed --fixed-bank --strong --root-trials
reject --resume seed --root-trials
reject --resume seed --split-work 2000
export R14_BRANCH_LIMIT=100000000 R14_BRANCH_WORK=1200000000
for bank in full compact; do
    R14_BRANCH_BANK=$bank "$here/benchmark-r14-branch.sh" "$binary" seed "$bank"
    [[ $(fields "$bank/producer.json" 'verified starter_lower lower_bound') == $'true\t61\t62' ]]
    [[ $(fields "$bank/comparison.json" 'attempted winner') == $'5\troot_reuse' ]]
    [[ $(fields "$bank/root_reuse.json" 'retained_closed tree_solves') == $'2\t1' ]]
    [[ $(fields "$bank/root_resolve.json" 'retained_closed tree_solves') == $'0\t3' ]]
    for arm in ordinary root_resolve root_reuse deep_resolve deep_reuse; do
        options=()
        if [[ $arm == root_* ]]; then options+=(--root-trials); fi
        if [[ $arm == deep_* ]]; then options+=(--strong); fi
        if [[ $arm == *_resolve ]]; then options+=(--resolve-children); fi
        name=$bank-$arm
        rc=0
        env PATH=/nonexistent "$binary" certify --resume seed --out "$name" --fixed-bank --branch-bank "$bank" \
            --work "$R14_BRANCH_WORK" --split-work "$R14_BRANCH_LIMIT" --branch-scale 64 "${options[@]}" >"$name.json" || rc=$?
        [[ $rc == 3 ]]
        env PATH=/nonexistent "$binary" verify --certificate "$name" >"$name.checked"
        member "$name.json" discovery
        [[ $(fields "$name.checked" 'verified lower_bound proof_sha256') == "$(fields "$bank/$arm.json" 'verified lower proof_sha256')" ]]
        [[ $(fields "$bank/$arm.json" 'work solves pivots leaves') == "$(fields discovery.json 'branch_work branch_nodes branch_pivots branch_leaves')" ]]
    done
done
# Keep a winning receipt while testing later challengers with little spare
# memory. The compact panel must preserve every arm's verified bytes.
rc=0
env PATH=/nonexistent "$binary" certify --resume seed --out small --compare-splits --branch-bank compact \
    --memory-mib 4 --work "$R14_BRANCH_WORK" --split-work "$R14_BRANCH_LIMIT" --branch-scale 64 >small.json || rc=$?
[[ $rc == 3 ]]
cmp small/proof.txt compact/run/proof.txt
member small.json discovery
member discovery.json comparison
member comparison.json arms
for arm in ordinary root_resolve root_reuse deep_resolve deep_reuse; do
    member arms.json "$arm"
    [[ $(fields "$arm.json" 'verified proof_sha256') == "$(fields "compact/$arm.json" 'verified proof_sha256')" ]]
done
# Truncation must retain the parent and cannot leak a successful earlier arm.
R14_BRANCH_LIMIT=1000000 R14_BRANCH_BANK=full "$here/benchmark-r14-branch.sh" "$binary" seed truncated
[[ $(fields truncated/comparison.json 'attempted winner') == $'5\tnone' ]]
cmp seed/proof.txt truncated/run/proof.txt
# Independent verifier of the summary must reject tampered records.
printf ' ' >>compact/producer.json
if "$here/benchmark-r14-branch-summary.sh" compact >/dev/null 2>&1; then exit 1; fi
