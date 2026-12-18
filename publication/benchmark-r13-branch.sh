#!/usr/bin/env bash
# Pair a verified starting certificate with a frozen checkpoint on its
# identical source. The two directories can differ so that a last completed
# search can be replayed against the bound that preceded its winning split.
set -euo pipefail
export LC_ALL=C
(( $# == 6 || $# == 8 )) || {
    echo 'usage: benchmark-r13-branch.sh BINARY CERTIFICATE CHECKPOINT OUTPUT {compact|full} WORK [CPU1 CPU2]' >&2
    exit 2
}
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
binary=$(realpath -e -- "$1")
certificate=$(realpath -e -- "$2")
checkpoint=$(realpath -e -- "$3")
out=$(realpath -m -- "$4")
bank=$5
work=$6
seconds=${R13_BRANCH_SECONDS:-1200}
[[ $seconds =~ ^[1-9][0-9]*$ ]] || exit 2
[[ -x $binary && ( $bank == compact || $bank == full ) && $work =~ ^[1-9][0-9]*$ ]] || exit 2
if (( $# == 8 )); then [[ $7 =~ ^[0-9]+$ && $8 =~ ^[0-9]+$ && $7 != "$8" ]] || exit 2; fi
cmp "$certificate/source.pb" "$checkpoint/source.pb"
mkdir -- "$out"
printf "R13_BRANCH_SECONDS=%q " "$seconds" >"$out/pair.cmd"
printf '%q ' "$(realpath -e -- "$0")" "$binary" "$certificate" "$checkpoint" "$out" "${@:5}" >>"$out/pair.cmd"
printf '\n' >>"$out/pair.cmd"
cd "$out"
mkdir seed
cp -- "$certificate"/{source.pb,proof.txt} "$checkpoint/discovery.bin" seed/
sha256sum -- "$binary" seed/{source.pb,proof.txt,discovery.bin} >inputs.sha256
limits=(--verify-work 120000000000 --seconds "$seconds" --memory-mib 4096)
invoke() {
    local phase=$1 code=0
    shift
    printf '%q ' "$@" >"$phase.cmd"
    printf '\n' >>"$phase.cmd"
    "$@" >"$phase.json" 2>"$phase.stderr" || code=$?
    printf '%s\n' "$code" >"$phase.exit"
    [[ $code == 0 || ( $phase == producer && $code == 3 ) ]] || { cat "$phase.stderr" >&2; return 1; }
}
native() {
    executable=()
    if [[ -n $1 ]]; then executable+=(taskset -c "$1"); fi
    executable+=(env PATH=/nonexistent "$binary")
}
arm() (
    local name=$1
    native "$2"
    shift 2
    mkdir "$name"
    cd "$name"
    invoke producer "${executable[@]}" certify --resume "$out/seed" --out "$PWD/run" \
        --fixed-bank --branch-bank "$bank" --work "$work" "${limits[@]}" "$@"
    cmp producer.json run/RESULT.json
    mkdir replay
    cp -- run/{proof.txt,source.pb} replay/
    invoke checked "${executable[@]}" verify --certificate "$PWD/replay" "${limits[@]}"
    sha256sum -- run/* replay/* *.json *.exit *.cmd >files.sha256
)
native "${7:-}"
invoke parent "${executable[@]}" verify --source "$PWD/seed/source.pb" --proof "$PWD/seed/proof.txt" "${limits[@]}"
arm ordinary "${7:-}" &
first=$!
arm strong "${8:-}" --strong &
second=$!
failed=0
wait "$first" || failed=1
wait "$second" || failed=1
(( !failed )) || exit 1
sha256sum --check --quiet inputs.sha256
sha256sum -- pair.cmd inputs.sha256 parent.{json,exit,cmd} ordinary/files.sha256 strong/files.sha256 >trial.sha256
"$here/benchmark-r13-branch-summary.sh" "$out" "$bank" "$work"
