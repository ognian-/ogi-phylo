#!/usr/bin/env bash
# Run one predeclared trial. An allowance failure is a censored trial.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 5 )) || die 'usage: benchmark-r16-depth.sh BIN R15_ARCHIVE DEST_ROOT d3|d4 1-all|2-all|4-all|4-first|4-direct'
bin=$(realpath -e -- "$1")
base=$(realpath -e -- "$2/growth/$4-tail")
arm=$5
case "$4" in
    d3) cap=180000000000; state=18b49d9f256ab19e506ac3b5c7ae89cd2ab7fbf9e19030cfe6ef466d7d16fedc;;
    d4) cap=90000000000;  state=35dde38516a4284d5755c11945ef8e5ba9adec6b95233416376403a820520989;;
    *) die 'unknown case';;
esac
case "$arm" in
    1-all|2-all|4-all|4-first|4-direct) ;;
    *) die 'unknown arm';;
esac
[[ $(digest "$base/proof.txt") == "$(row "$here/R15-growth.tsv" "$4" tail | cut -f54)" &&
   $(digest "$base/discovery.bin") == "$state" ]] || die 'incorrect tail'
mkdir -p -- "$3/$4"
mkdir -- "$3/$4/$arm"
out=$(realpath -e -- "$3/$4/$arm")
sweeps=${arm%-*}
policy=${arm#*-}
sha256sum -- "$bin" "$base"/{proof.txt,discovery.bin,source.pb} "$here"/benchmark-r16-depth{.sh,-plan.md} > "$out/inputs.sha256"
cmd=("$bin" refit --fast --history --resume "$base" --out "$out/run" --rounds "$((4/sweeps))" --sweeps "$sweeps"
     --nominate "$policy" --work "$cap" --verify-work 120000000000 --seconds 1800 --memory-mib 4096)
printf '%q ' PATH=/nonexistent "${cmd[@]}" > "$out/cmd.sh"
echo >> "$out/cmd.sh"
code=0
PATH=/nonexistent "${cmd[@]}" > "$out/stdout.json" 2> "$out/stderr" || code=$?
echo "$code" > "$out/code"
sha256sum --quiet -c "$out/inputs.sha256"
if (( code != 0 )); then
    [[ $code == 2 && ! -e $out/run && ! -s $out/stdout.json ]] &&
        grep -Eq 'limit reached|deadline reached' "$out/stderr" || { cat "$out/stderr" >&2; die 'unexpected failure'; }
    echo "$4 $arm capped"
    exit 0
fi
cmp "$out/stdout.json" "$out/run/RESULT.json"
cat "$out/stdout.json"
