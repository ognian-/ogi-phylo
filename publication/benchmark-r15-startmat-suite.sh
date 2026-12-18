#!/usr/bin/env bash
# Serial reproduction. Every optimizer is independently pinned to one logical
# processor. The archived runs overlapped on a shared host.
set -euo pipefail
export LC_ALL=C
(( $# == 4 )) || { echo 'usage: benchmark-r15-startmat-suite.sh RESULTS_ROOT R15_FOUNDER NEW_DIR CPU' >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
A=$(realpath -e -- "$1")
pilot=$(realpath -e -- "$2")
mkdir -- "$3"
D=$(realpath -e -- "$3")
cpu=$4
taskset -pc "$cpu" "$BASHPID" >/dev/null
R=$A/larch3-r12.SDetaCcP
E=$A/larch3-r14.Gf6cTdtK
L=$E/final/install/bin/larch3
S=$A/startmat-radius-band-comparison/deferred-chart/early/scout/work
stem=$here/benchmark-r15-startmat
sha256sum --quiet -c - <<PINS
83aa6e2b8cc783dae523fa35d310b164c67d4f797a17fd3ff741edda74bfb333  $L
3c4b3e75a7033b69640b3fb626efdf78f1249aa46e7c422e202380a36fe36cb8  $pilot/larch3
154f75c0312d89719e0f91ccd0a9a898f262499ba96c5744b9fd508a5c1eeeb5  $pilot/larch3-literal
f00659493afc8e12e07e4574d7613dc26ed3a97dd0e1d8cb25fd18a54d8f57c8  $E/founder/live-replay/literals.tsv
69415191182671639fbb4a3414ba36b7e17c3edaa5396321373e291a8d41b793  $R/startmat/control/search/LEDGER.jsonl
233cc8a3da56216bb92dd2359696a660bf062284cb9c9232c93bfa048a04671f  $R/startmat/founders/search/LEDGER.jsonl
PINS
"$stem-build.sh" "$E" "$D/census"
for seed in founders control; do
    tree=$R/startmat/$seed/search/spr-leader.pb
    if [[ $seed == founders ]]; then
        hash=cf40275bfa8f934d32fd5f4847e0b7668a55f40e9d013d13756b24d0fcffbefc
    else
        hash=3f9e06c7e4ae3f8f5603fe7168fc66f9051490ee8e7904d1fb377181b950c39c
        "$stem.sh" "$L" "$tree" "$hash" "$D/control-single" "$cpu" single 30000000000 6
        "$stem-replay.sh" "$R" "$E" "$D/control-single" "$D/control-single-replay" "$cpu"
        "$stem-pin.sh" "$R" "$D/control-single" "$D/control-single-proof" "$cpu"
    fi
    "$stem.sh" "$pilot/larch3" "$tree" "$hash" "$D/$seed-protected" "$cpu" protected 30000000000 6
    "$stem-replay.sh" "$R" "$E" "$D/$seed-protected" "$D/$seed-protected-replay" "$cpu" pin
    cp -a -- "$D/$seed-protected-replay/proof-replay" "$D/$seed-protected-proof"
done
for name in founder-5 founder-9 omit-7 omit-8 founder-12 founder-18 literal-5 literal-9 scout-middle scout-wide; do
    program=$L flags=()
    case $name in
        scout-middle) tree=$S/0009-scout-polish-middle/witness.pb
            hash=da8b0e7b213f2a33fbc68750f79fa214ec5fa57bea60d93acd8e92215492a6e0 ;;
        scout-wide) tree=$S/0010-scout-polish-wide/witness.pb
            hash=2364762808adf4901a6b0e313e3fd2cbff51592929fda9af6506366edea88fa5 ;;
        *)
            input=${name/literal-/founder-}.pb
            tree=$E/founder/live/run/$input
            hash=$(awk -v path="$input" '$2==path {print $5}' "$E/founder/live-replay/literals.tsv")
            if [[ $name == literal-* ]]; then program=$pilot/larch3-literal; flags=(literal); fi ;;
    esac
    "$stem.sh" "$program" "$tree" "$hash" "$D/$name" "$cpu" single 12000000000 3 "${flags[@]}"
    "$stem-replay.sh" "$R" "$E" "$D/$name" "$D/$name-replay" "$cpu"
done
for id in 5 9; do
    if [[ $id == 5 ]]; then hash=6f2c3b43ed8264cee4070eb58f3b7362268071818f58df3c0dd5a682522b107f
    else hash=b3fc1be1315726b78519059af48861cf8a25580337a87aa1018179cebf955cae; fi
    "$stem.sh" "$pilot/larch3-literal" "$D/control-protected/run/founder-$id.pb" "$hash" \
        "$D/other-$id" "$cpu" single 12000000000 1 literal
    "$stem-replay.sh" "$R" "$E" "$D/other-$id" "$D/other-$id-replay" "$cpu"
done
for group in first second literal scouts other; do
    "$stem-history.sh" "$E" "$D" "$D/census/private" "$D/$group-history" "$cpu" "$group"
done
"$stem-report.pl" "$E" "$D" "$D/full" full
