#!/usr/bin/env bash
# No discovery path accepts a historical operand. One immutable opening
# per process, with deterministic comparisons only after the native inputs
# have been extracted and sealed.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r15-operands: $*" >&2; exit 1; }
(( $# >= 3 && $# <= 5 )) || die 'usage: benchmark-r15-operands.sh R13 R14 NEW_DIR [CPU [SEALED_LEDGERS]]'
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
s=$(realpath -e -- "$1")
e=$(realpath -e -- "$2")
hist=$s/extracted/receipts/d10/historical
cpu=${4:-4}
[[ $cpu =~ ^[0-9]+$ ]] || die 'single CPU expected'
mkdir -- "$3"
out=$(realpath -e -- "$3")
ledger=$out/ledgers
digest() { sha256sum | cut -d' ' -f1; }
sha256sum -- "$here"/benchmark-r15-operands{.sh,.cpp,-read.cpp,-pay.awk} "$here/R15-operands-inputs.tsv" > "$out/inputs.sha256"
if (( $# == 5 )); then
    ledger=$(realpath -e -- "$5")
else
    mkdir "$ledger"
fi
(
    # Match the checked production build, including the release headers.
    cd "$e/final/build"
    flags=$(sed -n 's/^  "command": "\(.*\) -o .*production_branch.cpp.o.*/\1/p' compile_commands.json | head -1)
    read -ra cc <<< "$flags"
    [[ -x ${cc[0]:-} ]] || die 'matching production compiler and compile_commands.json required'
    libs=(liblarch3_runtime.a liblarch3_core.a libogi/common/libogi_io.a libogi/common/libogi_memory.a
          ckit/libckit_grammar.a ckit/libckit_core.a)
    taskset -c "$cpu" "${cc[@]}" -I"$e/release/src" -c "$here/benchmark-r15-operands-read.cpp" -o "$out/read.o"
    taskset -c "$cpu" "${cc[0]}" -O3 -Wl,--gc-sections -nodefaultlibs -Wl,-z,defs,-z,now,--no-undefined \
        "$out/read.o" -o "$out/read" "${libs[@]}" -lgcc -lc
    sha256sum -- "$out/read" > "$out/reader.sha256"
)
cd "$out"
taskset -c "$cpu" "${CXX:-g++}" -std=c++20 -O3 -march=native -Wall -Wextra -Wpedantic \
    "$here/benchmark-r15-operands.cpp" -o analyze

# These processes receive only compact-new and the resulting native
# data. Run them before any historical input is opened for comparison.
native() {
    local bank=$1 src=$2 arm mode bound
    local exe=$e/final/build/larch3
    local cmd=(taskset -c "$cpu" env PATH=/nonexistent)
    "${cmd[@]}" ./analyze --native-menu "$bank" > menu.dat
    "${cmd[@]}" ./read "$src" --chart < menu.dat > native.dat 2> native.log
    [[ $(digest < menu.dat) == cb4a5b9c02f9bd4ac8dbde8173963f07c8029e67501460a2c3a046a0140a10fe &&
       $(digest < native.dat) == bc5569b799911d62666c5caa127aff4ecb3316201a0c39e9bc1e0dce14bf10bc ]] ||
        die 'changed native menu or repricing'
    awk 'BEGIN{OFS="\t"; print "subset","supports","uses","paid_refs","chart_calls","caps","common_work","chart_work","contact_or_metric_raise","chart_additional_raise"}
        function add(id,     floor) {
            n[id]++; u[id]+=$2; p[id]+=$3; c[id]+=($12>0); cap[id]+=$10; w[id]+=$11; t[id]+=$12
            floor=$7>$8?$7:$8
            gross[id]+=(floor>$4); chart[id]+=($9>floor && $9>$4)
        }
        NR>1{add("all"); if($2)add("interaction"); if($3)add("paid"); if(!$2&&!$3)add("sample"); if($5==32)add("width32")}
        END{split("all interaction paid sample width32",s," "); for(i=1;i<=5;i++){j=s[i];print j,n[j],u[j],p[j],c[j],cap[j],w[j],t[j],gross[j],chart[j]}}' native.dat > native.tsv
    taskset -c "$cpu" awk -f "$here/benchmark-r15-operands-pay.awk" native.dat menu.dat "$bank" > pay.dat
    printf 'arm\tnumerator\tdenominator\tlower\tbuild_work\tverify_work\tproof_sha256\n' > payments.tsv
    for arm in fixed first second raised; do
        mode=--raised
        [[ $arm != fixed ]] || mode=--fixed
        # Unique old debits 62 and 61 distinguish the two positive changes.
        awk -v a="$arm" 'NF>4 && ((a=="first"&&$2==61)||(a=="second"&&$2==62)){$4=0} {print}' pay.dat |
            "${cmd[@]}" ./read "$src" "$mode" > "$arm.txt" 2> "$arm.log"
        "${cmd[@]}" "$exe" verify --source "$src/source.pb" --proof "$PWD/$arm.txt" \
            --verify-work 120000000000 --seconds 3600 --memory-mib 4096 > "$arm.json"
        bound=$(sed -n 's/^fixed=[0-9]*\/[0-9]* lower=\([0-9]*\) work=.*/\1/p' "$arm.log")
        grep -Fq '"verified":true,"proof_version":5' "$arm.json"
        grep -Fq "\"lower_bound\":$bound,\"upper_bound\":629," "$arm.json"
        awk -v arm="$arm" -v hash="$(digest < "$arm.txt")" -F'[=/ ]' '
            NR==1{n=$2;d=$3;lb=$5;w=$7}
            NR==2{split($0,m,"\"verify_work\":");split(m[2],v,",");if(!n||!d||!lb||!w||!v[1])exit 1;
            print arm,n,d,lb,w,v[1],hash}' OFS='\t' "$arm.log" "$arm.json" >> payments.tsv
    done
    sha256sum -- "$exe" read *.dat *.txt >> inputs.sha256
}
while IFS=$'\t' read -r name pin expected; do
    case $name in
        case) continue ;;
        held|prefix|compact-new|compact-repeat|historical)
            src=$e/d10/main/$name/seed
            files=(source.pb proof.txt discovery.bin)
            args=("$src" "$src/discovery.bin") ;;
        retained)
            src=$hist
            files=(source.pb proof.txt)
            args=("$src") ;;
        *) die "unknown case $name" ;;
    esac
    [[ $(cd "$src" && sha256sum -- "${files[@]}" | digest) == "$pin" ]] || die "input mismatch $name"
    for file in "${files[@]}"; do sha256sum -- "$src/$file" >> inputs.sha256; done
    if (( $# != 5 )); then
        taskset -c "$cpu" env PATH=/nonexistent "$out/read" "${args[@]}" \
            > "$ledger/$name.dat" 2> "$ledger/$name.log" || { cat "$ledger/$name.log" >&2; exit 1; }
    fi
    [[ $(digest < "$ledger/$name.dat") == "$expected" ]] || die "ledger mismatch $name"
    sha256sum -- "$ledger/$name.dat" >> inputs.sha256
    if [[ $name == compact-new ]]; then native "$ledger/$name.dat" "$src"; fi
done < "$here/R15-operands-inputs.tsv"
taskset -c "$cpu" env PATH=/nonexistent ./analyze "$ledger" "$hist/proof.txt"
sha256sum --quiet -c inputs.sha256
sha256sum -- analyze inputs.sha256 ./*.tsv > results.sha256
