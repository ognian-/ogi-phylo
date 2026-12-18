#!/usr/bin/env bash
# Replay the exact late pair, original 12B sibling allowance.
set -euo pipefail
export LC_ALL=C
journal_replay() {
    (( $# == 4 )) || { echo "usage: $0 ARCHIVE_ROOT NEW_BINARY NEW_DIR CPU" >&2; exit 1; }
    local here A H R
    here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
    A=$(realpath -e -- "$1")
    mkdir -- "$3"
    H=$(realpath -e -- "$3")
    R=$A/larch3-r16.ukqoVen2/founder
    for name in late-{ascending,wide}-{literal,normalized}; do
        ln -s "$R/$name" "$H/$name"
        ln -s "$R/$name-replay" "$H/$name-replay"
    done
    "$here/benchmark-r16-startmat.sh" "$A" "$2" "$H" "$4" late horizon
    taskset -c "$4" "$here/benchmark-r16-startmat-replay.pl" "$A" "$H/late-horizon"
    # The 13B diagnostic is the complete trace predicted at 12B.
    cmp "$R/late-13b-replay/matched.tsv" "$H/late-horizon-replay/matched.tsv"
    cmp "$R/late-13b-replay/checked.tsv" "$H/late-horizon-replay/checked.tsv"
}
journal_replay "$@"
