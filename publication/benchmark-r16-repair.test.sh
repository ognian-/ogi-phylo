#!/usr/bin/env bash
# A positive split fixture, policy equivalence and finite-budget checks.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo 'usage: benchmark-r16-repair.test.sh LARCH3 NEW_WORK_DIRECTORY' >&2; exit 2; }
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
reject --source star.pb --compare-admission
reject --resume seed --compare-admission --compare-repairs
reject --resume seed --compare-admission --admission first
reject --resume seed --admission diverse
reject --resume seed --fixed-bank --admission unknown
reject --resume seed --fixed-bank --admission first --admission light
reject --resume seed --fixed-bank --admission light --branch-bank full
reject --resume seed --compare-admission --strong
reject --resume seed --compare-admission --cumulative-trials
reject --resume seed --compare-admission --compare-splits
reject --resume seed --compare-admission --branch-bank full
reject --resume seed --compare-admission --revalidate
reject --resume seed --compare-admission --leaf-cache
reject --resume seed --compare-admission --branch-percent 40
reject --resume seed --compare-admission --operands
reject --resume seed --fixed-bank --cumulative-trials
reject --resume seed --fixed-bank --strong --cumulative-trials --branch-bank full
reject --resume seed --strong --cumulative-trials --cumulative-trials
export R16_REPAIR_LIMIT=100000000 R16_REPAIR_WORK=1200000000
"$here/benchmark-r16-repair.sh" "$binary" seed compact
[[ $(fields compact/producer.json 'verified starter_lower lower_bound') == $'true\t61\t62' ]]
[[ $(fields compact/comparison.json 'attempted winner') == $'4\tall' ]]
for arm in all first light diverse; do
    rc=0
    env PATH=/nonexistent "$binary" certify --resume seed --out "$arm" --fixed-bank --branch-bank compact \
        --work "$R16_REPAIR_WORK" --split-work "$R16_REPAIR_LIMIT" --branch-scale 64 \
        --strong --cumulative-trials --revalidate --admission "$arm" >"$arm.json" || rc=$?
    [[ $rc == 3 ]]
    env PATH=/nonexistent "$binary" verify --certificate "$arm" >"$arm.checked"
    member "$arm.json" discovery
    [[ $(fields "$arm.checked" 'verified lower_bound proof_sha256') == "$(fields "compact/$arm.json" 'verified lower proof_sha256')" ]]
    [[ $(fields "compact/$arm.json" 'work solves pivots leaves') == "$(fields discovery.json 'branch_work branch_nodes branch_pivots branch_leaves')" ]]
    member discovery.json strong
    [[ $(fields strong.json 'cumulative_trials trial_limit') == $'true\t33333333' ]]
    member discovery.json fixed_bank
    [[ $(fields fixed_bank.json mode) == "$arm" ]]
done
# No proof may be published after truncating all arms.
R16_REPAIR_LIMIT=1000000 "$here/benchmark-r16-repair.sh" "$binary" seed truncated
[[ $(fields truncated/comparison.json 'attempted winner') == $'4\tnone' ]]
cmp seed/proof.txt truncated/run/proof.txt
# Verify digest checks before parsing any result.
printf ' ' >>compact/producer.json
if "$here/benchmark-r16-repair-summary.sh" compact >/dev/null 2>&1; then exit 1; fi
