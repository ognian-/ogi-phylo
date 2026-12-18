#!/usr/bin/env bash
# Read full native fit histories. The R14 d1 control repeats an R13
# trajectory exactly. Check it as a replay without counting it twice.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-forecast: $*" >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
sources=("$here"/benchmark-r14-forecast{.cpp,-features.hpp,-reader.hpp,.sh,.test.sh,-segments.awk}
         "$here"/benchmark-r13-forecast-{features,data}.hpp "$here/bench-json.awk")
build(){
    local cxx=${CXX:-g++}
    "$cxx" --version >compiler.txt
    "$cxx" -std=c++20 -Wall -Wextra -Wpedantic -O2 "${sources[0]}" -o forecast
    "$here/benchmark-r14-forecast.test.sh" "$PWD/forecast"
    sha256sum -- "${sources[@]}" compiler.txt forecast >build.sha256
}
if (( $# == 2 )) && [[ $1 == --compile-only ]]; then
    mkdir -- "$2"; cd -- "$2"; build; exit 0
fi
(( $# == 4 || $# == 5 )) || die 'usage: benchmark-r14-forecast.sh R12 R13 R14 NEW_DIR [PREBUILT] | --compile-only NEW_DIR'
r=$(realpath -e -- "$1")
s=$(realpath -e -- "$2")
e=$(realpath -e -- "$3")
mkdir -- "$4"
out=$(realpath -e -- "$4")
sha() { sha256sum <"$1" | cut -d' ' -f1; }
sha256sum -- "${sources[@]}" >"$out/inputs.sha256"
keys='verified lower_bound history history_frames history_sha256 work verify_work history_work elapsed_ns peak_bytes converged'
printf 'dataset\tepoch\tarm\tsegment\tparent_proof\t%s\n' "${keys// /$'\t'}" >"$out/sources.tsv"
capture(){
    local chain=$1 d=$2 epoch=$3 arm=$4 segment=$5 dir=$6 parent=$7 fields proof verified lower history frames digest
    fields=$(awk -v keys="$keys" -f "$here/bench-json.awk" "$dir/RESULT.json")
    read -r verified lower history frames digest _ <<<"$fields"
    [[ $verified == true && $history == true && $frames -gt 0 ]] || die "unverified $segment"
    [[ $digest == "$(sha "$dir/HISTORY.tsv")" ]] || die "changed $segment history"
    proof=$(sha "$parent/proof.txt")
    [[ $(awk -F '\t' '$1=="P" {print $3; exit}' "$dir/HISTORY.tsv") == "$proof" ]] || die "wrong $segment parent"
    cmp "$parent/source.pb" "$dir/source.pb"
    printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$d" "$epoch" "$arm" "$segment" "$proof" "$fields" >>"$out/sources.tsv"
    sha256sum -- "$dir"/{HISTORY.tsv,RESULT.json,proof.txt,source.pb} "$parent"/{proof.txt,source.pb} >>"$out/inputs.sha256"
    if [[ $chain != replay ]]; then
        printf '%s\t%s\t%s\t%s\t%s\n' "$chain" "$d" "$epoch" "$arm" "$dir/HISTORY.tsv" >>"$out/roster.tsv"
    fi
}
p=$r/portfolio/trials/d1/retained/portfolios/run
capture projection d1 r13 projection old "$s/d1/full/projections/run" "$p"
capture replay d1 r14 control replay "$e/contact/control/run" "$p"
cmp "$e/contact/control/run/HISTORY.tsv" "$s/d1/full/projections/run/HISTORY.tsv"
capture contacts d1 r14 contacts contacts "$e/contact/contacts/run" "$p"
capture d3 d3 r13 growth opening "$s/panel/d3/a" "$r/d3continue"
capture d3 d3 r13 growth prefix1 "$s/prices/1" "$s/fast/growth/d3step/fast/run"
capture d3 d3 r13 growth prefix2 "$s/prices/2" "$s/fast/follow/1/run"
capture d3 d3 r13 growth prefix3 "$s/prices/3" "$s/fast/follow/2/run"
capture d3 d3 r13 growth tail "$s/d3-tail" "$s/fast/follow/3/run"
capture d3 d3 r14 growth base "$e/growth/d3-base" "$s/d3-tail"
capture d3 d3 r14 growth more "$e/growth/d3-more" "$e/growth/d3-base"
capture d4 d4 r13 growth long "$s/d4/long" "$r/d4late"
capture d4 d4 r14 growth base "$e/growth/d4-base" "$s/d4/long"
capture d4 d4 r14 growth more "$e/growth/d4-more" "$e/growth/d4-base"
if (( $# == 5 ));then
    cp -- "$5"/{compiler.txt,forecast,build.sha256} "$out/"
    cd "$out"
    sha256sum --quiet -c build.sha256
    sha256sum -- "${sources[@]}" compiler.txt forecast |cmp - build.sha256
else
    cd "$out";build
fi
./forecast roster.tsv
printf 'segment\ttarget\tmodel\tdatasets\ttransitions\tauc\tap\thits50\thits200\tmass50\toutside_direct50\tsupport_reach50\n' >segments.tsv
awk -f "$here/benchmark-r14-forecast-segments.awk" frames.tsv scores.tsv | sort >>segments.tsv
sha256sum --quiet -c inputs.sha256
sha256sum -- *.tsv forecast compiler.txt build.sha256 inputs.sha256 >SHA256SUMS
