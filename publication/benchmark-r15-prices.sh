#!/usr/bin/env bash
# Exact fixed-prefix d4 bundle study. Reuse an archive with "audit" or
# run all seven native controls in a fresh directory. No production edits.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r15-prices: $*" >&2; exit 1; }
(( $# >= 3 && $# <= 6 )) || die 'usage: benchmark-r15-prices.sh R14_DIR R15_DIR PRICE_DIR [all|audit|core [CPU_A [CPU_B]]]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
r=$(realpath -e -- "$1")
e=$(realpath -e -- "$2")
mode=${4:-all}
cpu=${5:-6}
other=${6:-12}
[[ $mode == all || $mode == audit || $mode == core ]] || die 'invalid mode'
if [[ $mode == all ]]; then mkdir -- "$3"; fi
p=$(realpath -e -- "$3")
cd -- "$p"
taskset -cp "$cpu" $$ >/dev/null
old=$r/final/install/bin/larch3
source=$r/growth/d4-tail
history=$source/HISTORY.tsv
future=$e/growth/d4-base/HISTORY.tsv
digest() { sha256sum | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
[[ $(digest < "$old") == 83aa6e2b8cc783dae523fa35d310b164c67d4f797a17fd3ff741edda74bfb333 &&
   $(digest < "$history") == fba6349c72ef267d69483c383cbbff2ea55e446db1e58d452dd5c36d6e2e72a1 &&
   $(digest < "$source/proof.txt") == 8f6729dcfb1d76b24934bc7b22d389af13183dc497d006aa414a76588b9d56b2 &&
   $(digest < "$source/source.pb") == 8960b2d3b58a563650c5ba6364a828ae3524f8e46e7e47a2ec65d54ec401d175 &&
   $(digest < "$future") == 5d3b01d33a878732f4cca126c8a4f92eb0a850da255879ad6a852417f7416103 ]] ||
    die 'unknown source, growth history or verifier'

single_round() (
    local target=$1 base=$2 core=$3
    mkdir -- "$target"
    cd -- "$target"
    sha256sum "$old" "$base"/{proof.txt,source.pb,discovery.bin} > inputs.sha256
    cmd=(taskset -c "$core" env PATH=/nonexistent "$old" refit --fast --incremental --history
         --rounds 1 --resume "$base" --work 400000000000 --verify-work 100000000000
         --seconds 3600 --memory-mib 4096 --out "$PWD/run")
    { printf '%q ' "${cmd[@]}"; echo; } > command
    "${cmd[@]}" > log.json 2> error || { cat error >&2; exit 1; }
)
prefix_check() (
    cd -- "$1"
    sha256sum --quiet -c inputs.sha256
    cmp log.json run/RESULT.json
    [[ $(fields log.json 'verified converged limited history_sha256') == \
       "$(tab true true false "$(digest < run/HISTORY.tsv)")" ]] || die 'unverified parent'
    cmp <(sed '$d' run/HISTORY.tsv) <(awk -F '\t' '$1=="F" && $2==2 {exit} {print}' "$2")
)
menus() {
    # Two positive new payments in a bank with no new cuts. Identify
    # their coalition from the existing observation before any omissions.
    awk -F '\t' -v o="$1/" '
        $1=="R"&&$2==2 {
            k=$4
            if($5!=3 && $5!=4)exit 1
            added[k]=1
            print k > (o "full")
            if(k!="p46698") print k > (o "no-shape")
            if(k!="p46669") print k > (o "no-incidence")
            if(k!="p46669"&&k!="p46698") print k > (o "neither")
            if(k=="p46669"||k=="p46698")print k > (o "pair")
            if(k=="p46669")print k > (o "incidence")
            if(k=="p46698")print k > (o "shape")
        }
        $1=="M" && $2==2 && $4 in added {
            if($4!="p46669" && $4!="p46698")exit 1
            ++paid[$4]
        }
        END{if(paid["p46669"]!=1||paid["p46698"]!=1)exit 1}
    ' "$history"
}
queue() {
    local core=$1
    shift
    for name in "$@"; do
        "$here/benchmark-r15-prices-fit.sh" "$p/larch3" "$p/parent/run" "$history" 2 \
            "$p/menu/$name" "$p/$name" "$core"
    done
}
if [[ $mode == all ]]; then
    cp -- "${APPEND_BINARY:-$e/append/larch3}" larch3
    mkdir menu
    menus menu
    single_round parent "$r/growth/d4-more" "$cpu" & first=$!
    single_round later "$source" "$other" & second=$!
    wait "$first"
    wait "$second"
fi
prefix_check parent "$history"
prefix_check later "$future"
if [[ $mode == all ]]; then
    queue "$cpu" no-shape incidence neither full & first=$!
    queue "$other" pair shape no-incidence & second=$!
    wait "$first"
    wait "$second"
fi
mkdir -p analysis/menu
menus analysis/menu
cmp parent/run/source.pb "$source/source.pb"
parent_sha=$(digest < parent/run/proof.txt)
keys='warm basis basis_used shifted_keys appended appended_cuts final_rows pivots append_work pricing_work work verify_work paid numerator denominator lower_bound'
tab bank "${keys// /$'\t'}" proof_sha256 > analysis/work.tsv
sha256sum "$here"/benchmark-r15-prices* "$here"/{benchmark-r14-forecast-reader.hpp,benchmark-r13-forecast-data.hpp,bench-json.awk} \
    "$source"/{source.pb,proof.txt,HISTORY.tsv} "$future" "$old" "$p/larch3" \
    "$p"/{parent,later}/run/{source.pb,proof.txt,HISTORY.tsv,discovery.bin,RESULT.json} > analysis/inputs.sha256
args=()
arms=(pair no-shape shape incidence no-incidence neither)
if [[ $mode != core ]]; then arms+=(full); fi
for name in "${arms[@]}"; do
    cmp "analysis/menu/$name" "menu/$name"
    (cd -- "$name" && sha256sum --quiet -c inputs.sha256 SHA256SUMS)
    cmp "$name/run/source.pb" "$source/source.pb"
    meta=$name/run/RESULT.json
    add=$(wc -l < "menu/$name")
    [[ $(fields "$meta" 'verified converged limited basis_used warm appended appended_cuts retained_prior upper_bound lower_bound history_sha256') == \
        "$(tab true true false true 360 "$add" 0 false 14227 11047 "$(digest < "$name/run/HISTORY.tsv")")" ]] || die "unexpected solve $name"
    tab "$name" "$(fields "$meta" "$keys")" "$(digest < "$name/run/proof.txt")" >> analysis/work.tsv
    sha256sum "$p/$name"/{map.tsv,inputs.sha256,SHA256SUMS,run/HISTORY.tsv,run/proof.txt,run/RESULT.json} >> analysis/inputs.sha256
    args+=("$name=$p/$name")
done
cd analysis
"${CXX:-g++}" -std=c++20 -Wall -Wextra -O1 "$here/benchmark-r15-prices-audit.cpp" -o audit
./audit "$history" 2 "$parent_sha" "${args[@]}"
sha256sum --quiet -c inputs.sha256
sha256sum *.tsv menu/* audit inputs.sha256 > SHA256SUMS
cat bounds.tsv
if [[ ! -e "$p/replay" ]]; then
    "$here/benchmark-r15-prices-replay.sh" "$r" "$p" "$PWD" "$p/replay" "$other"
fi
(cd "$p/replay" && sha256sum --quiet -c inputs.sha256 SHA256SUMS)
cmp "$p/replay/no-shape.txt" "$p/incidence/run/proof.txt"
cmp "$p/replay/old.txt" "$p/neither/run/proof.txt"
awk -F '\t' 'NR==FNR{q[$1]=$13"/"$14;next} FNR>1{if(q[$1]!=$2"/"$3)exit 1; ++n} END{if(n!=3)exit 1}' \
    banks.tsv "$p/replay/replay.tsv"
