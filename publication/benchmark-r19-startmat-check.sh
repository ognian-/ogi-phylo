#!/usr/bin/env bash
# Independent frozen R12 readback of every unique TREE in a group.
# Preserve individual aliases. DAGs are inputs to native exchange only.
set -euo pipefail
export LC_ALL=C
(( $# == 4 )) || { echo "usage: $0 RESULTS OUT CPU {pairs|inputs|f[24]|[pq][024h]}" >&2; exit 1; }
A=$(realpath -e -- "$1")
O=$(realpath -e -- "$2")
taskset -pc "$3" "$BASHPID" >/dev/null
group=$4
E=$A/larch3-r18.5ojYkZo9
raw=$E/cold/Startmat/solution/source.pb
checker=$A/larch3-r14.Gf6cTdtK/founder/checker/check
[[ $(sha256sum < "$checker" | cut -d' ' -f1) == 02d5bf285eb428e5fcfcda17c53683ef8cd5263d9f6ebc9624d8eb168abe1b16 ]]
[[ $(sha256sum < "$raw" | cut -d' ' -f1) == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 ]]
case $group in
    inputs) jobs=();;
    pairs) jobs=(direct-{a,b,c,d} {exchange,continue}-{ab,ba,aa,bb,cd,dc,cc,dd});;
    f[24]|[pq][024h]) jobs=("exchange-$group" "continue-$group");;
    *) exit 2;;
esac
mkdir "$O/read-$group"
cd "$O/read-$group"
taskset -pc "$BASHPID" > affinity
sha256sum "$checker" "$raw" > inputs.sha256
declare -A known=()
paths=()
record(){
    local file=$1 alias=$2 h
    h=$(sha256sum < "$file" | cut -d' ' -f1)
    if [[ -z ${known[$h]+x} ]]; then
        known[$h]=${#paths[@]}
        paths+=("$file")
        sha256sum "$file" >> inputs.sha256
    fi
    printf '%s\t%s\t%s\n' "${known[$h]}" "$h" "$alias" >> files.tsv
}
if [[ $group == pairs ]]; then record "$raw" founder; fi
if [[ $group == inputs ]]; then
    for name in pair{1,2}-{larch3,matOptimize}; do
        record "$A/startmat-drift-delivery.sph8fovk/final-drift-s2000-420s-$name/final.native.pb" "inputs/$name"
    done
fi
if [[ $group == q* ]]; then
    (cd "$O/union-$group" && sha256sum --quiet -c SHA256SUMS inputs.sha256)
    while read -r hash file; do
        if [[ $file == "$O"/*/witness.pb ]]; then
            record "$file" "union-$group/comparison/${file#"$O"/}"
        elif [[ $file == */witness.pb ]]; then
            record "$file" "union-$group/${file#"$A"/}"
        fi
    done < "$O/union-$group/inputs.sha256"
fi
shopt -s nullglob
for job in "${jobs[@]}"; do
    (cd "$O/$job" && sha256sum --quiet -c SHA256SUMS inputs.sha256)
    sha256sum "$O/$job/SHA256SUMS" >> inputs.sha256
    for f in "$O/$job/run/"*.pb; do
        if [[ $group != pairs && ${f##*/} == input-0.pb ]]; then continue; fi
        record "$f" "$job/${f##*/}"
    done
done
printf '%q ' taskset -c "$3" env -i PATH=/nonexistent LC_ALL=C "$checker" "$raw" "${paths[@]}" > invoke.cmd
echo >> invoke.cmd
rc=0
TIMEFORMAT='%3R %3U %3S'
{ time env -i PATH=/nonexistent LC_ALL=C "$checker" "$raw" "${paths[@]}" > checked.tsv 2> stderr || rc=$?; } 2> time
echo "$rc" > code
[[ $rc == 0 && $(wc -l < checked.tsv) == ${#paths[@]} ]]
sha256sum --quiet -c inputs.sha256
sha256sum affinity inputs.sha256 files.tsv invoke.cmd checked.tsv code stderr time > SHA256SUMS
cat time
