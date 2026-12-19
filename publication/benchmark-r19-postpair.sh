#!/usr/bin/env bash
# Assisted comparison of the two sealed R19 Startmat witnesses only.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo "usage: $0 RESULTS NEW_DIRECTORY" >&2; exit 1; }
A=$(realpath -e -- "$1")
E=$A/larch3-r19.FpyeaYQr
B=$E/final/install/bin/larch3
checker=$A/larch3-r14.Gf6cTdtK/founder/checker/check
raw=$E/cold/Startmat/solution/source.pb
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
report=$here/benchmark-r19-postpair-report.pl
for name in launch cold-Startmat repeat-Startmat; do
    [[ -s $E/$name.code && $(<"$E/$name.code") == 0 ]] || { echo "unsealed $name" >&2; exit 1; }
done
for panel in cold repeat; do
    [[ -s "$E/$panel/Startmat/SHA256SUMS" ]]
done
taskset -pc 0,2,4,6 "$BASHPID" >/dev/null
digest(){ sha256sum < "$1" | cut -d' ' -f1; }
[[ $(digest "$B") == 21415e4d94072777ca9c51514c73a587b22a203ca97eee1f9ad70d48091a9c55 ]]
[[ $(digest "$checker") == 02d5bf285eb428e5fcfcda17c53683ef8cd5263d9f6ebc9624d8eb168abe1b16 ]]
[[ $(digest "$raw") == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 ]]
for panel in cold repeat; do
    (cd "$E/$panel/Startmat" && sha256sum --quiet -c SHA256SUMS &&
        cmp solution/RESULT.json replay.json && cmp solution/source.pb "$raw")
done
mkdir "$2"
O=$(realpath -e -- "$2")
cd "$O"
sha256sum "$B" "$checker" "$raw" "$E"/{cold,repeat}/Startmat/SHA256SUMS \
          "$E"/{launch,cold-Startmat,repeat-Startmat}.code > parents.sha256
cp -p "$here"/benchmark-r19-postpair{.sh,-report.pl} .
date -u > start
declare -A parent=([c]="$E/cold/Startmat/solution/witness.pb" [r]="$E/repeat/Startmat/solution/witness.pb")
timed(){
    local d=$1 status=0
    shift
    printf '%q ' taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "$@" > "$d/invoke.cmd"
    echo >> "$d/invoke.cmd"
    taskset -pc "$BASHPID" > "$d/affinity"
    date -u > "$d/start"
    TIMEFORMAT='%3R %3U %3S'
    { time env -i PATH=/nonexistent LC_ALL=C "$@" > "$d/stdout" 2> "$d/stderr" || status=$?; } 2> "$d/time"
    date -u > "$d/end"
    echo "$status" > "$d/code"
    echo "$d $status $(cat "$d/time")"
    [[ $status == 0 || ( $status == 3 && $d != read-* && $d != verify ) ]]
}
seal(){
    (cd "$1" && sha256sum --quiet -c inputs.sha256 &&
        find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
}
optimize(){
    local mode=$1 id=$2 d=$1-$2 src donor
    local -a args inputs
    mkdir "$d"
    src=${parent[${id:0:1}]}
    if [[ $mode == exchange ]]; then
        donor=${parent[${id:1:1}]}
        args=(--donor "$donor" --tbr-passes 0)
        inputs=("$B" "$src" "$donor")
    else
        if [[ $mode == continue ]]; then src=$O/exchange-$id/run/exchange.pb; fi
        args=(--founder-arm single --literal-start --founder-work 12000000000 --founder-rounds 1)
        inputs=("$B" "$src")
    fi
    sha256sum "${inputs[@]}" > "$d/inputs.sha256"
    timed "$d" "$B" optimize --refine --source "$src" --threads 1 --memory-mib 8192 \
          --seconds 1200 --seed 799403361 "${args[@]}" --out "$O/$d/run"
    cmp "$src" "$d/run/source.pb"
    if [[ $mode == exchange ]]; then cmp "$donor" "$d/run/input-0.pb"; fi
    seal "$d"
}
lane(){
    local cpu=$1 id=$2 d=read-$2 file h job
    local -a jobs=(exchange-"$id" continue-"$id") paths=()
    local -A seen=()
    taskset -pc "$cpu" "$BASHPID" >/dev/null
    optimize exchange "$id"
    optimize continue "$id"
    if [[ ${id:0:1} == "${id:1:1}" ]]; then
        optimize direct "${id:0:1}"
        jobs+=(direct-"${id:0:1}")
    fi
    mkdir "$d"
    for job in "${jobs[@]}"; do
        for file in "$job"/run/*.pb; do
            h=$(digest "$file")
            if [[ -z ${seen[$h]+x} ]]; then
                seen[$h]=${#paths[@]}
                paths+=("$O/$file")
            fi
            printf '%s\t%s\t%s\n' "${seen[$h]}" "$h" "$file" >> "$d/files.tsv"
        done
    done
    sha256sum "$checker" "$raw" "${paths[@]}" > "$d/inputs.sha256"
    timed "$d" "$checker" "$raw" "${paths[@]}"
    seal "$d"
}
pids=()
lane 0 cr & pids+=("$!")
lane 2 rc & pids+=("$!")
lane 4 cc & pids+=("$!")
lane 6 rr & pids+=("$!")
failure=0
for pid in "${pids[@]}"; do wait "$pid" || failure=1; done
(( failure == 0 )) || { echo "see retained lane logs" >&2; exit 1; }
cpu=0
taskset -pc "$cpu" "$BASHPID" >/dev/null
winner=$("$report" "$A" "$O" select)
echo "$winner" > selection
if [[ $winner != none ]]; then
    tree=$O/$winner/run/witness.pb
    budget=(--seconds 1200 --memory-mib 8192 --verify-work 120000000000)
    mkdir issue
    sha256sum "$B" "$raw" "$tree" > issue/inputs.sha256
    timed issue "$B" certify --source "$raw" --witness "$tree" --no-improve \
          --work 40000000000 "${budget[@]}" --out "$O/issue/run"
    cmp "$raw" issue/run/source.pb
    cmp "$tree" issue/run/witness.pb
    seal issue
    mkdir verify
    sha256sum "$B" "$O"/issue/run/{source.pb,witness.pb,proof.txt} > verify/inputs.sha256
    timed verify "$B" verify --certificate "$O/issue/run" "${budget[@]}"
    seal verify
fi
"$report" "$A" "$O" report
date -u > end
sha256sum --quiet -c parents.sha256
sha256sum */SHA256SUMS parents.sha256 selection start end benchmark-r19-postpair* report/* > SHA256SUMS
sha256sum --quiet -c SHA256SUMS
