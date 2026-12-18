#!/usr/bin/env bash
# Compare five independent split policies on a single native immutable bank.
set -euo pipefail
export LC_ALL=C
(( $# == 3 || $# == 4 )) || {
    echo 'usage: benchmark-r14-branch.sh BINARY SEED OUTPUT [CPU]' >&2
    exit 2
}
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
binary=$(realpath -e -- "$1")
seed=$(realpath -e -- "$2")
out=$(realpath -m -- "$3")
bank=${R14_BRANCH_BANK:-compact}
limit=${R14_BRANCH_LIMIT:-2000000000}
work=${R14_BRANCH_WORK:-96000000000}
[[ $bank == compact || $bank == full ]] || exit 2
[[ $limit =~ ^[1-9][0-9]*$ && $work =~ ^[1-9][0-9]*$ && -x $binary ]] || exit 2
executable=()
if (( $# == 4 )); then
    [[ $4 =~ ^[0-9]+$ ]] || exit 2
    executable+=(taskset -c "$4")
fi
executable+=(env PATH=/nonexistent "$binary")
mkdir -- "$out"
printf 'R14_BRANCH_BANK=%q R14_BRANCH_LIMIT=%q R14_BRANCH_WORK=%q ' "$bank" "$limit" "$work" >"$out/trial.cmd"
printf '%q ' "$here/benchmark-r14-branch.sh" "$binary" "$seed" "$out" "${@:4}" >>"$out/trial.cmd"
printf '\n' >>"$out/trial.cmd"
cd "$out"
mkdir seed
cp -- "$seed"/{source.pb,proof.txt,discovery.bin} seed/
sha256sum -- "$binary" seed/{source.pb,proof.txt,discovery.bin} >inputs.sha256
limits=(--verify-work 120000000000 --seconds 3600 --memory-mib 4096)
invoke() {
    local phase=$1 code=0
    shift
    printf '%q ' "$@" >"$phase.cmd"
    printf '\n' >>"$phase.cmd"
    "$@" >"$phase.json" 2>"$phase.stderr" || code=$?
    printf '%s\n' "$code" >"$phase.exit"
    [[ $code == 0 || ( $phase == producer && $code == 3 ) ]] || { cat "$phase.stderr" >&2; return 1; }
}
invoke parent "${executable[@]}" verify --source "$PWD/seed/source.pb" --proof "$PWD/seed/proof.txt" "${limits[@]}"
invoke producer "${executable[@]}" certify --resume "$PWD/seed" --out "$PWD/run" \
    --compare-splits --branch-bank "$bank" --branch-scale 64 --split-work "$limit" --work "$work" "${limits[@]}"
cmp producer.json run/RESULT.json
cmp seed/discovery.bin run/discovery.bin
mkdir replay
cp -- run/{proof.txt,source.pb} replay/
invoke checked "${executable[@]}" verify --certificate "$PWD/replay" "${limits[@]}"
sha256sum --check --quiet inputs.sha256
sha256sum -- trial.cmd inputs.sha256 run/* replay/* *.json *.exit parent.cmd producer.cmd checked.cmd >files.sha256
"$here/benchmark-r14-branch-summary.sh" "$out"
