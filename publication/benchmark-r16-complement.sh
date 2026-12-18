#!/usr/bin/env bash
# Run a matched refit arm on each frozen R15 native continuation.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r16-complement: $*" >&2; exit 1; }
(( $# == 5 )) || die 'usage: benchmark-r16-complement.sh BINARY R15 DEST {control|portable} {d1|d4}'
bin=$(realpath -e -- "$1")
r=$(realpath -e -- "$2")
arm=$4
id=$5
hash() { sha256sum < "$1" | cut -d' ' -f1; }
case "$id" in
  d1)
    parent=$r/contact/complements/run
    checkpoint=97f9e513b2e61743b7ee72c465eaf516c6ac664fb79e4878aaff19a8c287c69d
    flags=(--incremental --rounds 1 --projections --mixed --complements)
    ;;
  d4)
    parent=$r/growth/d4-tail
    checkpoint=35dde38516a4284d5755c11945ef8e5ba9adec6b95233416376403a820520989
    flags=(--rotate 1 --selective --directional --deduplicate)
    ;;
  *) die "unknown dataset" ;;
esac
case "$arm" in
  control) ;;
  portable) flags+=(--portable) ;;
  *) die "unknown arm" ;;
esac
[[ $(hash "$parent/discovery.bin") == "$checkpoint" ]] || die 'parent mismatch'
mkdir -p -- "$3"
dest=$(realpath -e -- "$3")/$id-$arm
mkdir -- "$dest"
cmd=("$bin" refit --resume "$parent" --out "$dest/run" --history --fast
     --work 200000000000 --verify-work 120000000000 --memory-mib 4096 --seconds 1800 "${flags[@]}")
{ printf '%q ' PATH=/nonexistent "${cmd[@]}"; echo; } > "$dest/producer.cmd"
sha256sum -- "$bin" "$parent"/{source.pb,proof.txt,discovery.bin} > "$dest/inputs.sha256"
PATH=/nonexistent "${cmd[@]}" > "$dest/result.json" 2> "$dest/stderr"
cmp "$dest/result.json" "$dest/run/RESULT.json"
sha256sum -c "$dest/inputs.sha256"
