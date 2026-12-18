#!/usr/bin/env bash
# Run both one-tree searches serially with equal limits. Preserve each
# writer's complete output. Replay is a separate, independently timed step.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r12-startmat: $*" >&2; exit 1; }
(( $# == 3 || $# == 5 )) || die 'usage: benchmark-r12-startmat.sh R12_BINARY RESULTS_ROOT NEW_DIR [CONTROL_CPUS FOUNDERS_CPUS]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
a=$(realpath -e -- "$2")
r11="$a/larch3-activation.r4byyuCr/verified/install/bin/larch3"
s="$a/startmat-matoptimize-plateau.vovZicRi/baseline/verify/tree.native.pb"
file_digest() { sha256sum < "$1" | cut -d' ' -f1; }
[[ -x $bin && -x $r11 ]] || die 'missing optimizer'
[[ $(file_digest "$s") == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 &&
   $(file_digest "$r11") == d0205e6aef2fe1a44102993d1d2513c3595b8ec87f50df2d0679215de3295d4a ]] ||
  die 'changed founder or R11 baseline'
mkdir -- "$3"
out=$(realpath -e -- "$3")
run_search() {
    local arm=$1 cpus=$2 rc=0
    shift 2
    local -a cmd=( "$@" --source "$s" --cpus "$cpus" --seed 799403361
        --plateau-spr-seconds 900 --seconds 2400 --memory-mib 16384 --tbr-passes 0 --out "$out/$arm" )
    sha256sum -- "${cmd[0]}" "$s" > "$out/$arm.sha256"
    printf '%q ' PATH=/nonexistent "${cmd[@]}" > "$out/$arm.cmd"
    echo >> "$out/$arm.cmd"
    date -u > "$out/$arm.start"
    { time PATH=/nonexistent "${cmd[@]}" > "$out/$arm.out" 2> "$out/$arm.err" || rc=$?; } 2> "$out/$arm.timing"
    date -u > "$out/$arm.end"
    echo "$rc" > "$out/$arm.code"
    [[ $rc == 0 || $rc == 3 ]] || die "$arm failed with exit $rc"
    sha256sum --quiet -c "$out/$arm.sha256"
    cmp -- "$s" "$out/$arm/source.pb"
}
run_search control "${4:-8,10,12,14}" "$r11" optimize
run_search founders "${5:-1,3,5,7}" "$bin" optimize --founders
"$here/benchmark-r12-startmat-replay.sh" "$a" "$out" "$out/replay"
