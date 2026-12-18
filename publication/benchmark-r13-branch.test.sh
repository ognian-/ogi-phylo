#!/usr/bin/env bash
# Small CLI regression. Generate the same star example as production_branch.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo 'usage: benchmark-r13-branch.test.sh LARCH3 NEW_WORK_DIRECTORY' >&2; exit 2; }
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
    env PATH=/nonexistent "$binary" certify --out bad --fixed-bank "$@" >bad.json 2>bad.err || rc=$?
    [[ $rc == 2 && ! -e bad ]]
}
reject --source star.pb
reject --resume relaxed --fixed-bank
reject --resume relaxed --branch-percent 40
reject --resume relaxed --early-challenger
reject --resume relaxed --operands
reject --resume relaxed --prefix large
reject --resume relaxed --restore proof
reject --resume relaxed --pilot-rounds 1
reject --resume relaxed --no-improve
mkdir stale
cp -- relaxed/{source.pb,proof.txt} stale/
reject --resume stale
printf 'modified\n' >stale/discovery.bin
reject --resume stale
for bank in compact full; do
    for policy in ordinary strong; do
        name=$bank-$policy
        args=()
        if [[ $bank == full ]]; then args+=(--branch-bank full); fi
        if [[ $policy == strong ]]; then args+=(--strong); fi
        rc=0
        env PATH=/nonexistent "$binary" certify --resume relaxed --fixed-bank "${args[@]}" --work 300000000 \
            --seconds 60 --out "$name" >"$name.json" || rc=$?
        [[ $rc == 0 || $rc == 3 ]]
        cmp relaxed/discovery.bin "$name/discovery.bin"
        member "$name.json" discovery
        member discovery.json fixed_bank
        [[ $(fields fixed_bank.json 'ready started') == $'true\ttrue' ]]
        [[ $(fields discovery.json 'solves passes growth branch_percent early_attempted') == $'1\t0\t0\t100\tfalse' ]]
        fields fixed_bank.json 'target rows initial_rows full_sha256 initial_sha256' >"$name.start"
        env PATH=/nonexistent "$binary" verify --source "$name/source.pb" --proof "$name/proof.txt" >"$name.checked"
        keys='verified lower_bound upper_bound proof_sha256 source_sha256'
        [[ $(fields "$name.checked" "$keys") == "$(fields "$name.json" "$keys")" ]]
    done
    cmp "$bank-ordinary.start" "$bank-strong.start"
done
