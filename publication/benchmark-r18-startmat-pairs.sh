#!/usr/bin/env bash
# Held-out R17 leader and every retained scout neutral at intake.
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo "usage: $0 ARCHIVE_ROOT OUT CPU {leader|scout1|scout2} {literal|normalized}" >&2; exit 1; }
A=$(realpath -e -- "$1")
mkdir -p "$2"
E=$(realpath -e -- "$2")
P=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
R=$A/larch3-r17.beSc2vA4
S=$R/repeat/Startmat/solution/optimization/search
bin=$R/final/install/bin/larch3
[[ $(sha256sum < "$bin" |cut -d' ' -f1) == 834cbc109c90abe8e99e21b24805c72dbb537490ddf7b37c6371e4a8fc22290b ]]
cmp "$R/cold/Startmat/solution/optimization/search/spr-leader.pb" "$S/spr-leader.pb"
case $4 in
    leader) tree=$S/spr-leader.pb; hash=05438077ee88b8ae4f1e39198465c65f7cef5cc79e8f65a6b1005565aab6f5e3;;
    scout1) tree=$S/spr-donor-000001.pb; hash=680a01a02e0925ef5882df2521710d226c71bb77ebe4043cd061f2507eed4a6f;;
    scout2) tree=$S/spr-donor-000002.pb; hash=8f9641b14b35ff94a3df004a64e32488ee09b473271e291aa96e68ff050b5cf0;;
    *) exit 2;;
esac
flags=()
case $5 in
    literal) flags=(literal);;
    normalized) ;;
    *) exit 2;;
esac
dest=$E/$4-$5
"$P/benchmark-r15-startmat.sh" "$bin" "$tree" "$hash" "$dest" "$3" single 12000000000 1 "${flags[@]}"
"$P/benchmark-r15-startmat-replay.sh" "$A/larch3-r12.SDetaCcP" "$A/larch3-r14.Gf6cTdtK" "$dest" "$dest-replay" "$3"
