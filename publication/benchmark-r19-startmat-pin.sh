#!/usr/bin/env bash
# Rebind the assisted DC tree to the original founder. Replay AB using
# its historical proof and the newly generated indexed witness.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo "usage: $0 RESULTS OUT CPU" >&2; exit 1; }
A=$(realpath -e -- "$1")
O=$(realpath -e -- "$2")
taskset -pc "$3" "$BASHPID" >/dev/null
E=$A/larch3-r18.5ojYkZo9
B=$E/final/install/bin/larch3
source_file=$E/cold/Startmat/solution/source.pb
H=$A/atg-ab.AcpRA1PF/proofs/Startmat/lower
[[ $(sha256sum < "$source_file" | cut -d' ' -f1) == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 ]]
[[ $(sha256sum < "$B" | cut -d' ' -f1) == 113594911cfcdafce71f9d44bb09d56e720c271e1a14e65ee3d30e7acd36173a ]]
budget=(--seconds 1200 --verify-work 120000000000 --memory-mib 8192)
timed(){
    local label=$1 rc=0
    shift
    printf '%q ' taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "$B" "$@" > "$label.cmd"
    echo >> "$label.cmd"
    TIMEFORMAT='%3R %3U %3S'
    { time env -i PATH=/nonexistent LC_ALL=C "$B" "$@" > "$label.json" 2> "$label.err" || rc=$?; } 2> "$label.time"
    echo "$rc" > "$label.code"
    [[ $rc == 0 || ( $label == issue && $rc == 3 ) ]]
}
cpu=$3
for trial in dc ab; do
    for part in exchange continue; do
        (cd "$O/$part-$trial" && sha256sum --quiet -c SHA256SUMS inputs.sha256)
    done
    w=$O/continue-$trial/run/witness.pb
    cmp "$w" "$O/exchange-$trial/run/repair.pb"
    mkdir "$O/certify-$trial"
    cd "$O/certify-$trial"
    taskset -pc "$BASHPID" > affinity
    if [[ $trial == dc ]]; then
        sha256sum "$B" "$w" "$source_file" > inputs.sha256
        timed issue certify --source "$source_file" --witness "$w" --no-improve --work 40000000000 "${budget[@]}" --out "$PWD/run"
        cmp "$w" run/witness.pb
        cmp "$source_file" run/source.pb
        timed verify verify --certificate "$PWD/run" "${budget[@]}"
    else
        cmp "$w" "$H/witness.pb"
        sha256sum "$B" "$w" "$H/source.pb" "$H/proof.txt" > inputs.sha256
        timed verify verify --source "$H/source.pb" --proof "$H/proof.txt" --witness "$w" "${budget[@]}"
    fi
    sha256sum --quiet -c inputs.sha256
    cat verify.json
    find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
done
