#!/usr/bin/env bash
# Post hoc, fixed-bank calculations on the four-sweep histories.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 2 )) || die 'usage: benchmark-r16-depth-slack.sh TRIAL_ROOT NEW_REPORT'
root=$(realpath -e -- "$1")
mkdir -- "$2"
out=$(realpath -e -- "$2")
src=$here/benchmark-r16-depth-slack.cpp
sha256sum -- "$src" "$here"/benchmark-r1{5-forecast-cover,4-forecast-reader,3-forecast-data}.hpp \
    "$root"/d{3,4}/4-{all,first,direct}/run/HISTORY.tsv > "$out/inputs.sha256"
g++ -std=c++20 -O1 "$src" -o "$out/check"
{
    tab case arm omitted missed_payees violated violated_payees max_deficit_ticks scale \
        needed_for_ceiling needed_for_charge threshold_hits possible_solo solo_full_paid \
        old_8 new_8 old_16 new_16 old_32 new_32 old_64 new_64
    for id in d3 d4; do
        for arm in 4-direct 4-first; do "$out/check" "$id" "$arm" "$root/$id"; done
    done
} > "$out/slack.tsv"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && checksums > SHA256SUMS && cat slack.tsv)
