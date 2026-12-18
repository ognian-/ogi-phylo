#!/usr/bin/env bash
# A positive split fixture, policy equivalence and finite-budget checks.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo 'usage: benchmark-r15-branch.test.sh LARCH3 NEW_WORK_DIRECTORY' >&2; exit 2; }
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
reject --source star.pb --compare-repairs
reject --resume seed --compare-repairs --strong
reject --resume seed --compare-repairs --cumulative-trials
reject --resume seed --compare-repairs --compare-splits
reject --resume seed --compare-repairs --branch-bank full
reject --resume seed --compare-repairs --revalidate
reject --resume seed --compare-repairs --leaf-cache
reject --resume seed --compare-repairs --branch-percent 40
reject --resume seed --compare-repairs --operands
reject --resume seed --fixed-bank --cumulative-trials
reject --resume seed --fixed-bank --strong --cumulative-trials --branch-bank full
reject --resume seed --strong --cumulative-trials --cumulative-trials
export R15_BRANCH_LIMIT=100000000 R15_BRANCH_WORK=1200000000
"$here/benchmark-r15-branch.sh" "$binary" seed compact
[[ $(fields compact/producer.json 'verified starter_lower lower_bound') == $'true\t61\t62' ]]
[[ $(fields compact/comparison.json 'attempted winner') == $'5\trenewed' ]]
for arm in ordinary renewed cumulative renewed_replay cumulative_replay; do
    options=()
    if [[ $arm != ordinary ]]; then options+=(--strong); fi
    if [[ $arm == cumulative* ]]; then options+=(--cumulative-trials); fi
    if [[ $arm == *_replay ]]; then options+=(--revalidate); fi
    rc=0
    env PATH=/nonexistent "$binary" certify --resume seed --out "$arm" --fixed-bank --branch-bank compact \
        --work "$R15_BRANCH_WORK" --split-work "$R15_BRANCH_LIMIT" --branch-scale 64 "${options[@]}" >"$arm.json" || rc=$?
    [[ $rc == 3 ]]
    env PATH=/nonexistent "$binary" verify --certificate "$arm" >"$arm.checked"
    member "$arm.json" discovery
    [[ $(fields "$arm.checked" 'verified lower_bound proof_sha256') == "$(fields "compact/$arm.json" 'verified lower proof_sha256')" ]]
    [[ $(fields "compact/$arm.json" 'work solves pivots leaves') == "$(fields discovery.json 'branch_work branch_nodes branch_pivots branch_leaves')" ]]
    if [[ $arm == cumulative* ]]; then
        member discovery.json strong
        [[ $(fields strong.json 'cumulative_trials trial_limit') == $'true\t33333333' ]]
    fi
done
# A discovery campaign also shares its allowance with an early challenge.
rc=0
env PATH=/nonexistent "$binary" certify --resume seed --out early --branch-percent 40 \
    --branch-scale 4 --work 120000000 --seconds 60 --strong --cumulative-trials --revalidate \
    --early-challenger >early.json || rc=$?
[[ $rc == 3 ]]
env PATH=/nonexistent "$binary" verify --certificate early >early.checked
[[ $(fields early.checked 'verified lower_bound proof_sha256') == "$(fields early.json 'verified lower_bound proof_sha256')" ]]
member early.json discovery
member discovery.json strong
[[ $(fields discovery.json 'early_attempted branch_compact') == $'true\ttrue' ]]
read -r pooled cap spent <<<"$(fields strong.json 'cumulative_trials trial_limit trial_work')"
[[ $pooled == true ]]
(( 0 < spent && spent <= cap ))
# No proof may be published after truncating all arms.
R15_BRANCH_LIMIT=1000000 "$here/benchmark-r15-branch.sh" "$binary" seed truncated
[[ $(fields truncated/comparison.json 'attempted winner') == $'5\tnone' ]]
cmp seed/proof.txt truncated/run/proof.txt
# Verify digest checks before parsing any result.
printf ' ' >>compact/producer.json
if "$here/benchmark-r15-branch-summary.sh" compact >/dev/null 2>&1; then exit 1; fi
