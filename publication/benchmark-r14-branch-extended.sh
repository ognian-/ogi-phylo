#!/usr/bin/env bash
# Assisted follow-up on the support of the issued d10 628 split proof.
set -euo pipefail
export LC_ALL=C
(( $# == 4 || $# == 5 )) || { echo 'usage: benchmark-r14-branch-extended.sh LARCH3 SEED OUTPUT CPU [ordinary|reuse|compact]' >&2; exit 2; }
binary=$(realpath -e -- "$1")
seed=$(realpath -e -- "$2")
out=$(realpath -m -- "$3")
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
mkdir -- "$out"
cd "$out"
sha256sum -- "$binary" "$seed"/{proof.txt,source.pb,discovery.bin} >inputs.sha256
limits=(--verify-work 120000000000 --seconds 3600 --memory-mib 4096)
bank=full
case ${5:-reuse} in
    ordinary) policy=() ;;
    reuse) policy=(--strong) ;;
    compact) policy=(--strong); bank=compact ;;
    *) exit 2 ;;
esac
invoke() {
    local phase=$1 code=0
    shift
    printf '%q ' "$@" >"$phase.cmd"
    printf '\n' >>"$phase.cmd"
    "$@" >"$phase.json" 2>"$phase.stderr" || code=$?
    printf '%s\n' "$code" >"$phase.exit"
    [[ $code == 0 || ( $phase == producer && $code == 3 ) ]] || { cat "$phase.stderr" >&2; return 1; }
}
invoke producer taskset -c "$4" env PATH=/nonexistent "$binary" certify --resume "$seed" --out "$PWD/run" \
    --fixed-bank "${policy[@]}" --branch-bank "$bank" --branch-scale 64 --split-work 64000000000 --work 240000000000 "${limits[@]}"
cmp producer.json run/RESULT.json
cmp "$seed/discovery.bin" run/discovery.bin
mkdir replay
cp run/{source.pb,proof.txt} replay/
invoke checked taskset -c "$4" env PATH=/nonexistent "$binary" verify --certificate "$PWD/replay" "${limits[@]}"
sha256sum --check --quiet inputs.sha256
sha256sum -- inputs.sha256 run/* replay/* *.json *.exit *.cmd >files.sha256
keys='verified proof_sha256 proof_version lower_bound upper_bound observations_sha256 reference_sha256'
for file in producer checked; do awk -v keys="$keys" -f "$here/bench-json.awk" "$file.json" >"$file.tsv"; done
cmp producer.tsv checked.tsv
