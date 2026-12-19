#!/usr/bin/env bash
# Independent split diagnostic on two pass-224 checkpoints. No results return to solve.
set -euo pipefail
export LC_ALL=C
(( $# == 6 )) || { echo "usage: $0 RESEARCH_BINARY CHECKER ARCHIVE NEW_DIR CPU compare|close" >&2; exit 2; }
tool=$(realpath -e -- "$1")
bin=$(realpath -e -- "$2")
root=$(realpath -e -- "$3")
mkdir -- "$4"
out=$(realpath -e -- "$4")
cpu=$5
common=(taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C)
case $6 in
    compare) policy=(--compare-splits --split-work 8000000000 --work 96000000000) ;;
    close) policy=(--fixed-bank --strong --cumulative-trials --revalidate --admission diverse
                   --restore-percent 75 --branch-percent 100 --work 240000000000) ;;
    *) exit 2 ;;
esac
for arm in founder warm; do
    seed=$root/public/cold/d10/solution/step-12
    if [[ $arm == warm ]]; then seed=$root/d10/pivot-public/run; fi
    dir=$out/$arm
    mkdir "$dir"
    sha256sum -- "$tool" "$bin" "$seed"/{source.pb,proof.txt,discovery.bin,RESULT.json} >"$dir/inputs.sha256"
    cmd=("${common[@]}" "$tool" certify --resume "$seed" --out "$dir/run"
         "${policy[@]}" --branch-bank compact --branch-scale 16 --seconds 1200
         --memory-mib 8192 --verify-work 120000000000)
    printf '%q ' "${cmd[@]}" >"$dir/command"
    printf '\n' >>"$dir/command"
    rc=0
    "${cmd[@]}" </dev/null >"$dir/result.json" 2>"$dir/produce.log" || rc=$?
    echo "$rc" >"$dir/status"
    [[ $rc == 0 || $rc == 3 ]] || { cat "$dir/produce.log" >&2; exit 1; }
    cmp "$dir/result.json" "$dir/run/RESULT.json"
    cmp "$seed/source.pb" "$dir/run/source.pb"
    mkdir "$dir/offline"
    cp "$dir/run/"{source.pb,proof.txt} "$dir/offline/"
    cmd=("${common[@]}" "$bin" verify --certificate "$dir/offline"
        --seconds 1200 --memory-mib 8192 --verify-work 120000000000)
    printf '%q ' "${cmd[@]}" >"$dir/replay-command"
    printf '\n' >>"$dir/replay-command"
    "${cmd[@]}" </dev/null >"$dir/verified.json" 2>"$dir/replay.log"
    sha256sum --quiet -c "$dir/inputs.sha256"
    (cd "$dir"; find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
    echo "$(date -Is) $arm replayed"
done
