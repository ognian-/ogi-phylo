#!/usr/bin/env bash
# One fresh live trajectory, starting from the same R15 parent as R16.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 4 )) || die 'usage: depth BIN R15_ARCHIVE TRIAL_ROOT d3|d4'
bin=$(realpath -e -- "$1")
base=$(realpath -e -- "$2/growth/$4-tail")
case "$4" in
    d3) cap=180000000000; state=18b49d9f256ab19e506ac3b5c7ae89cd2ab7fbf9e19030cfe6ef466d7d16fedc;;
    d4) cap=90000000000;  state=35dde38516a4284d5755c11945ef8e5ba9adec6b95233416376403a820520989;;
    *) die 'unknown case';;
esac
[[ $(digest "$base/proof.txt") == "$(row "$here/R15-growth.tsv" "$4" tail | cut -f54)" &&
   $(digest "$base/discovery.bin") == "$state" ]] || die 'incorrect tail'
mkdir -p -- "$3"
mkdir -- "$3/$4"
cd -- "$3/$4"
sha256sum -- "$bin" "$base"/{proof.txt,discovery.bin,source.pb} "$here"/benchmark-r17-depth{.sh,-plan.md} > inputs.sha256
cmd=("$bin" refit --fast --history --resume "$base" --out "$PWD/run" --rounds 1 --sweeps 4
     --nominate direct --rescan --work "$cap" --verify-work 120000000000 --seconds 1800 --memory-mib 4096)
printf '%q ' PATH=/nonexistent "${cmd[@]}" > cmd.sh
echo >> cmd.sh
rc=0
PATH=/nonexistent "${cmd[@]}" > stdout.json 2> stderr || rc=$?
echo "$rc" > code
sha256sum --quiet -c inputs.sha256
if (( rc )); then
    [[ $rc == 2 && ! -e run && ! -s stdout.json ]] &&
        grep -Eq 'limit reached|deadline reached' stderr || { cat stderr >&2; die 'unexpected failure'; }
    echo "$4 capped"
else
    cmp stdout.json run/RESULT.json
    cat stdout.json
fi
checksums > SHA256SUMS
