#!/usr/bin/env bash
# Execute one frozen control panel (both writers), or one R16 horizon.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r16-startmat: $*" >&2; exit 1; }
# Parse the complete launch and receipt handling before a long native run.
run_startmat() {
(( $# == 6 )) || die 'usage: benchmark-r16-startmat.sh ARCHIVE_ROOT R16_BINARY OUT_ROOT CPU CASE {menu|single1|single2|horizon|reverse|13b|pin}'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
A=$(realpath -e -- "$1")
r12=$A/larch3-r12.SDetaCcP
r14=$A/larch3-r14.Gf6cTdtK
r15=$A/larch3-r15.yQd8R5mf/final/install/bin/larch3
mkdir -p -- "$3"
H=$(realpath -e -- "$3")
cpu=$4 group=$5 action=$6
[[ $cpu =~ ^[0-9]+$ ]] || die 'expected CPU number'
taskset -pc "$cpu" "$BASHPID" >/dev/null
case "$group" in
    late) labels=(- ascending wide);;
    portfolio|frontier|donors) labels=(- 1 2);;
    *) die 'unknown case';;
esac
declare -a trees hashes
while IFS=$'\t' read -r g i hash file; do
    [[ $g == "$group" ]] || continue
    trees[$i]=$A/$file
    hashes[$i]=$hash
    [[ $(sha256sum < "$A/$file" | cut -d' ' -f1) == "$hash" ]] || die "wrong input $file"
done < "$here/benchmark-r16-startmat-inputs.tsv"
case "$action" in
    menu)
        out=$H/$group
        checker=$r14/founder/checker/check
        census=$A/larch3-r15.yQd8R5mf/founder/census/private
        source=$r12/startmat/founders/source.pb
        [[ $(sha256sum < "$checker" | cut -d' ' -f1) == 02d5bf285eb428e5fcfcda17c53683ef8cd5263d9f6ebc9624d8eb168abe1b16 &&
           $(sha256sum < "$census" | cut -d' ' -f1) == 773135a67f939d6a6da8c72b829b97a914a1bed5d219fb1491e2d7b7e4e2b97b &&
           $(sha256sum < "$source" | cut -d' ' -f1) == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 ]] || die 'wrong census inputs'
        mkdir -- "$out"
        date -u > "$out/start"
        pair=("${trees[1]}" "${trees[2]}")
        sha256sum -- "${pair[@]}" "$checker" "$census" "$r15" "$source" > "$out/inputs.sha256"
        PATH=/nonexistent "$checker" "$source" "${pair[@]}" > "$out/pre.tsv"
        awk 'NR==1 {s=$2;o=$5;r=$6;t=$8}
             END {if (NR!=2 || $2!=s || $5!=o || $6!=r || t==$8) exit 1}' "$out/pre.tsv"
        PATH=/nonexistent "$census" 2 "${pair[@]}" "${pair[@]}" > "$out/rules.tsv" 2> "$out/work"
        awk 'NR>1 {n[$2]++; shared[$2]+=$3}
             END {for(i=0;i<2;++i)print i,n[i]+0,shared[i]+0}' "$out/rules.tsv" > "$out/counts"
        awk 'NR==1 {a=$2}
             NR==2 {print "Expected leader after three and four repairs and at 6B",a==$2?"abstain":(a>$2?"A":"B")}' \
            "$out/counts" > "$out/forecast.txt"
        (cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
        cat "$out/forecast.txt"
        exit;;
    single[12])
        i=${action: -1}
        [[ $(sha256sum < "$r15" | cut -d' ' -f1) == 14a4e98171742637db43e7c7d7cef3e0243767f513e2c93cc8a85779a2b5676e ]] || die 'wrong R15 binary'
        for mode in literal normalized; do
            flags=()
            if [[ $mode == literal ]]; then flags=(literal); fi
            path=$H/$group-${labels[i]}-$mode
            "$here/benchmark-r15-startmat.sh" "$r15" "${trees[i]}" "${hashes[i]}" "$path" "$cpu" single 12000000000 1 "${flags[@]}"
            "$here/benchmark-r15-startmat-replay.sh" "$r12" "$r14" "$path" "$path-replay" "$cpu"
        done
        exit;;
    pin)
        for i in 1 2; do
            path=$H/$group-${labels[i]}-literal
            "$here/benchmark-r15-startmat-pin.sh" "$r12" "$path" "$path-proof" "$cpu"
        done
        exit;;
    horizon|reverse|13b) ;;
    *) die 'unknown action';;
esac
bin=$(realpath -e -- "$2")
family=12000000000 seconds=3600
if [[ $action == 13b ]]; then
    [[ $group == late ]] || die '13b diagnostic requires late pair'
    family=13000000000 seconds=1150
fi
src=1 alt=2
if [[ $group == portfolio || $group == donors ]]; then src=2 alt=1; fi
if [[ $action == reverse ]]; then src=$alt alt=$((3-alt)); fi
out=$H/$group-$action
mkdir -- "$out"
taskset -pc "$BASHPID" > "$out/affinity"
inputs=("${trees[src]}" "${trees[alt]}")
if [[ $group == portfolio ]]; then inputs+=("${trees[3]}"); fi
sha256sum -- "$bin" "${inputs[@]}" > "$out/inputs.sha256"
cmd=("$bin" optimize --refine --founder-arm horizon --source "${inputs[0]}" --threads 1
     --founder-rounds 1 --founder-work 12000000000 --seconds "$seconds" --memory-mib 8192
     --founder-horizon 3 --family-work "$family" --literal-start --out "$out/run")
for donor in "${inputs[@]:1}"; do cmd+=(--donor "$donor"); done
printf '%q ' taskset -c "$cpu" env PATH=/nonexistent "${cmd[@]}" > "$out/invoke.cmd"
echo >> "$out/invoke.cmd"
ulimit -t "$seconds"
date -u > "$out/start"
TIMEFORMAT='%3R %3U %3S'
rc=0
{ time PATH=/nonexistent "${cmd[@]}" > "$out/stdout" 2> "$out/stderr" || rc=$?; } 2> "$out/time"
date -u > "$out/end"
echo "$rc" > "$out/code"
[[ $rc == 0 || $rc == 3 ]] || die "horizon failed with exit $rc"
cmp -- "${inputs[0]}" "$out/run/source.pb"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
cat "$out/time"
}
run_startmat "$@"
