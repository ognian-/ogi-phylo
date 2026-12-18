#!/usr/bin/env bash
# Smoke and accounting checks on the existing production optimizer fixture.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo "usage: $0 BINARY NEW_DIR" >&2; exit 2; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
mkdir -- "$2"
out=$(realpath -e -- "$2")
cmake -DLARCH3="$bin" -DTEST_DIR="$out" -P "$here/../tests/topology_certify/production_optimize.cmake"
fixtures=( "$out"/optimize-* )
cd "$out"
source_file=${fixtures[0]}/first.pb
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
object() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1"; }
trial() {
    local dest=$1 expect=$2 rc=0
    shift 2
    PATH=/nonexistent "$bin" optimize --source "$source_file" --out "$dest" --threads 1 --seconds 37 \
        --memory-mib 1024 "$@" > "$dest.out" 2> "$dest.err" || rc=$?
    [[ $rc == "$expect" ]] || { cat "$dest.err" >&2; exit 1; }
    if [[ $expect == 2 ]]; then [[ ! -e $dest/RESULT.json ]]; fi
}
trial missing 2 --founder-arm single
trial denied 2 --refine --founder-arm diverse --donor "${fixtures[0]}/second.pb"
trial repeated 2 --refine --founder-arm single --founder-arm diverse
trial invalid 2 --refine --founder-arm invalid
trial norounds 2 --refine --founder-arm single --founder-rounds 0
trial toomany 2 --refine --founder-arm single --founder-rounds 7
trial badwork 2 --refine --founder-arm single --founder-work 0
trial stray 2 --refine --founder-work 12
trial tbr 2 --refine --founder-arm diverse --tbr-passes 1
trial tiny 3 --refine --founder-arm diverse --founder-work 1
# The stored four-change assignment drops to three when repriced.
[[ $(fields tiny/RESULT.json 'upper_bound readback') == $'4\tsemantic' ]]
cmp "$source_file" tiny/witness.pb
for arm in single diverse all; do
    trial "$arm" 0 --refine --founder-arm "$arm" --founder-work 120000
    file="$arm/RESULT.json"
    [[ $(fields "$file" 'upper_bound actual_UA readback') == $'1\t0\tsemantic' ]]
    metrics=$(object "$file" trajectory | fields - 'arm work audit_work audited drift_eligible novel_clades productive_clades retained_clades')
    read -r mode work audit audited eligible novel productive retained <<< "$metrics"
    [[ $mode == "$arm" && $audited == true && $eligible == false ]]
    (( work<=96000 && audit<=24000 && novel>=productive && productive>=retained && retained>0 ))
    object "$file" founders | awk -v arm="$arm" -v start=4 -v upper=1 -v work="$work" -v audited=true \
        -f "$here/benchmark-r13-startmat-lineage.awk" > "$arm.tsv"
    grep -q $'\tassignment\t' "$arm.tsv"
    if [[ $arm != single ]]; then grep -q $'\texchange\t' "$arm.tsv"; fi
    if [[ $arm == diverse ]]; then awk '$14+0>0{seen=1} END{exit !seen}' "$arm.tsv"; fi
done
cmp single/founder-1.pb diverse/founder-1.pb
cmp single/founder-1.pb all/founder-1.pb
trial fresh 0 --founders --founder-arm diverse --plateau-spr-seconds 17
[[ $(object fresh/RESULT.json trajectory | fields - drift_eligible) == true ]]
echo 'R13 founder trajectories passed'
