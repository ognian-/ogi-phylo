#!/usr/bin/env bash
# Frozen d3 growth controls and prefix comparisons for d3 and d4.
# R14_DIR contains growth/{d3,d4}-base. Use a fresh output directory.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-prices: $*" >&2; exit 1; }
(( $# >= 3 && $# <= 5 )) || die 'usage: benchmark-r14-prices.sh R13_DIR R14_DIR OUT_DIR [CPU [all|controls|refits|analyze|extended|tail]]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
s=$(realpath -e -- "$1")
r=$(realpath -e -- "$s/../larch3-r12.SDetaCcP")
e=$(realpath -e -- "$2")
bin=$s/final/install/bin/larch3
cpu=${4:-6}
mode=${5:-all}
[[ $cpu =~ ^[0-9]+$ && $mode =~ ^(all|controls|refits|analyze|extended|tail)$ ]] || die 'invalid CPU or mode'
taskset -cp "$cpu" $$ >/dev/null
mkdir -p -- "$3"
out=$(realpath -e -- "$3")
cd -- "$out"
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
digest() { sha256sum | cut -d' ' -f1; }
check_input() {
    [[ $(cd "$1" && sha256sum source.pb proof.txt discovery.bin | digest) == "$2" ]] ||
        die "unexpected frozen bank $1"
}
[[ $(digest < "$bin") == 0ea3f55794898d13d1b5f90c885b08b0c34ede651f03194421fcf5dcdd03f6ef ]] ||
    die 'unexpected R13 verifier'
check_input "$s/fast/follow/3/run" e6dd1c7f51a3b4ab2d94912c02b6a9e1720485c815287e7998c7b4d891bbcac7
check_input "$s/d3-tail" 2a30b1a881cf62b08244ce50702a124539168bc9694357525d7b21132a3339e2
check_input "$s/d4/long" 337b5cc7f73794c5b1718c1a5a85cae833c1fb5a6dde8030c8719da5e736ad45

# Reproduce otherwise transient frames as separately verified certificates.
# No continuation here seeds the measured growing trajectory.
run() {
    local src=$1 name=$2 target=$3 rounds=$4 file=$5
    local -a opts=()
    if ((rounds)); then opts=(--rounds "$rounds"); fi
    sha256sum "$src"/{source.pb,proof.txt,discovery.bin,RESULT.json} >> "$file"
    local cmd=(taskset -c "$cpu" env PATH=/nonexistent "$bin" refit --fast --history "${opts[@]}"
               --resume "$src" --work 400000000000 --verify-work 100000000000 --seconds 3600
               --memory-mib 4096 --out "$out/$target")
    { printf '%q ' "${cmd[@]}"; echo; } > "$name.cmd"
    "${cmd[@]}" > "$name.json" 2> "$name.err"
    cmp "$name.json" "$target/RESULT.json"
}
if [[ $mode == controls || $mode == all ]]; then
    [[ ! -e d3-5 && ! -e d3-7 ]] || die 'prefix results already exist'
    date -u +%s > start.utc
    sha256sum "$bin" > controls-inputs.sha256
    run "$s/fast/follow/3/run" 5 d3-5 1 controls-inputs.sha256
    run "$s/d3-tail" 7 d3-7 1 controls-inputs.sha256
    sha256sum --quiet -c controls-inputs.sha256
    date -u +%s > complete.utc
    if [[ $mode == controls ]]; then exit 0; fi
fi
if [[ $mode == refits || $mode == all ]]; then
    [[ ! -e frozen4 && ! -e frozen5 && ! -e frozen6 && ! -e frozen7 ]] || die 'repricing results already exist'
    sha256sum "$bin" > frozen-inputs.sha256
    run "$s/fast/follow/3/run" f4 frozen4 0 frozen-inputs.sha256
    run "$out/d3-5" f5 frozen5 0 frozen-inputs.sha256
    run "$s/d3-tail" f6 frozen6 0 frozen-inputs.sha256
    run "$out/d3-7" f7 frozen7 0 frozen-inputs.sha256
    sha256sum --quiet -c frozen-inputs.sha256
    if [[ $mode == refits ]]; then exit 0; fi
fi
sha256sum --quiet -c controls-inputs.sha256 frozen-inputs.sha256
supplement=
if [[ $mode == extended || $mode == tail ]]; then
    supplement=additional
    if [[ $mode == tail ]]; then supplement=tail; fi
    mkdir -p -- "$supplement"
    cd -- "$supplement"
fi
check_input "$r/d3continue" 374721db4d37633cd8097188197edf65207f3e3fa6616cafd953002de872707c
check_input "$r/d4late" 1341f481bf90c2eb989dd2579a9d2b0d6b7eb7d606bb412002ac7739316f77fb
check_input "$s/fast/growth/d3step/fast/run" 8f2788d09975733cab8b56784f5e22e88b28eddfd886be10b9282c8fa168e9d1
check_input "$s/fast/follow/1/run" 7a9c1f2ff839078cb08f41ae4b3e7000cbdb79d93a13d39a81d6e00fe5b433c8
check_input "$s/fast/follow/2/run" be9e7af14516cd0691200a9f1c4cc8f3d4cfde8b97f6db2ad8e15628c421c3ba
keys='numerator denominator lower_bound paid final_rows work verify_work generation_work pricing_work pivots round_pricing_work round_pivots'
tab case label "${keys// /$'\t'}" proof_sha256 frames history > runs.tsv
sha256sum "$here"/benchmark-r14-prices.{sh,cpp} "$here"/{bench-json.awk,benchmark-r13-forecast-data.hpp} > analysis-inputs.sha256
add() {
    local id=$1 name=$2 path=$3 count=$4 metadata=$3/RESULT.json history=- hash data upper
    local expected=9364
    if [[ $id == d4 ]]; then expected=14227; fi
    [[ $(fields "$metadata" 'verified upper_bound') == "$(tab true "$expected")" ]] || die "unexpected endpoint $id/$name"
    hash=$(digest < "$path/proof.txt")
    sha256sum "$path"/{proof.txt,source.pb,RESULT.json} >> analysis-inputs.sha256
    if ((count)); then
        history=$path/HISTORY.tsv
        [[ $(fields "$metadata" 'history_frames history_sha256 fast converged limited violations') == \
           "$(tab "$count" "$(digest < "$history")" true true false 0)" ]] || die "unverified frame $name"
        sha256sum "$history" >> analysis-inputs.sha256
    fi
    data=$(fields "$metadata" "$keys")
    tab "$id" "$name" "$data" "$hash" "$count" "$history" >> runs.tsv
}
add d3 discovery0 "$r/d3continue" 0
add d3 discovery1 "$s/fast/growth/d3step/fast/run" 0
for i in 1 2 3; do add d3 discovery$((i+1)) "$s/fast/follow/$i/run" 0; done
add d3 frozen0 "$s/panel/d3/a" 1
for i in 1 2 3; do add d3 frozen$i "$s/prices/$i" 1; done
add d3 tail "$s/d3-tail" 3
add d3 extra "$e/growth/d3-base" 3
for i in 5 7; do add d3 single$i "$out/d3-$i" 2; done
for i in 4 5 6 7; do add d3 frozen$i "$out/frozen$i" 1; done
add d4 discovery0 "$r/d4late" 0
add d4 tail "$s/d4/long" 5
add d4 extra "$e/growth/d4-base" 3
if [[ $supplement ]]; then
    for id in d3 d4; do add "$id" more "$e/growth/$id-more" 5; done
fi
if [[ $mode == tail ]]; then
    reuse='rounds reuse_attempts reused reuse_fallbacks reuse_work reuse_basics reuse_zero reuse_slots'
    tab case "${reuse// /$'\t'}" > reuse.tsv
    for id in d3 d4; do
        path=$e/growth/$id-tail
        add "$id" incremental "$path" 3
        [[ $(fields "$path/RESULT.json" 'incremental rounds') == "$(tab true 2)" ]] || die "unexpected tail $id"
        tab "$id" "$(fields "$path/RESULT.json" "$reuse")" >> reuse.tsv
    done
fi
"${CXX:-g++}" -std=c++20 -O1 -Wall -Wextra "$here/benchmark-r14-prices.cpp" -o prices
./prices
sha256sum --quiet -c analysis-inputs.sha256
# Pin the LP controls and these tables independently of later analyses.
inputs=(analysis-inputs.sha256 prices {balance,batches,classes,covers,payments,prefixes,retention,runs,states}.tsv)
if [[ $mode == tail ]]; then inputs+=(reuse.tsv); fi
if [[ ! $supplement ]]; then
    inputs+=({5,7,f4,f5,f6,f7}.{cmd,err,json} {d3-5,d3-7,frozen4,frozen5,frozen6,frozen7}
             {controls,frozen}-inputs.sha256 {start,complete}.utc)
fi
find "${inputs[@]}" -type f -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
cat prefixes.tsv
