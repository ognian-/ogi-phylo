#!/usr/bin/env bash
# Reconstruct the frozen earlier transfers. The native solver is never run.
set -euo pipefail
export LC_ALL=C
die() { echo "r13 archive: $*" >&2; exit 1; }
(($#==3)) || die "usage: $0 ARCHIVES R12 NEW_DIR"
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
a=$(realpath -e -- "$1")
r=$(realpath -e -- "$2")
v=$a/larch3-banks.eLMNkfgH
o=$a/atg-resume.GAZBbePV/records/new/d4
mkdir -- "$3"; d=$(realpath -e -- "$3")
sha() { sha256sum < "$1" | cut -d' ' -f1; }
[[ $(sha "$r/SHA256SUMS") == 58137897e22c5f5701a8d93e93baab5373c8a153536abafaae975bf0a2ccaa31 ]] || die "wrong R12 archive"
[[ $(sha "$v/SHA256SUMS") == a808eb50288721406aaf55f46e577decc4f58e8c689d5fb6ab1ae887cc636789 &&
   $(sha "$o/bank.txt") == a5c31d39385a781530c19782bc378a7144f55b0d91720b600857f734213f96f8 &&
   $(sha "$o/proof.txt") == bdac7f4b6acdc897e2b1f7815c9a515f8c8b4c3338fa4b7f6e79ceff645766b0 ]] || die 'wrong R7 or historical donor'
cd "$r/final/build"
read -ra flags < <(ninja -t commands larch3 | awk '/ -c .*topology_certify_discovery_state.cpp$/ {sub(/ -MD .*/,"");print}')
libs=(liblarch3_runtime.a liblarch3_core.a libogi/common/libogi_{io,memory}.a ckit/libckit_{grammar,core}.a)
"${flags[@]}" -I"$r/release/src" -c "$here/benchmark-r13-forecast-archive.cpp" -o "$d/reader.o"
"${flags[0]}" -Wl,--gc-sections -nodefaultlibs "$d/reader.o" "${libs[@]}" -lgcc -lc -o "$d/reader"
sha256sum -- "$r/SHA256SUMS" "$v/SHA256SUMS" "$here"/benchmark-r13-forecast-archive.{cpp,sh} \
    "${libs[@]/#/"$PWD/"}" > "$d/inputs.sha256"
cd "$d"
printf 'bank\tpath\twork\tpeak_bytes\trss_kib\tuser_us\tsystem_us\telapsed_ns\n' > costs.tsv
capture() {
    local name=$1 dir=$2 path file root want start digest extra=()
    local files=(source.pb proof.txt)
    if [[ $dir == "$o" ]];then files+=(bank.txt); extra=("$o/bank.txt")
    else files+=(discovery.bin); fi
    if [[ $dir == "$v/"* ]];then root=$v;else root=$r;fi
    for file in "${files[@]}";do
        path=$dir/$file
        if [[ $dir != "$o" ]];then
            want=$(awk -v path="./${path#"$root"/}" '$2==path{print $1}' "$root/SHA256SUMS")
            [[ $(sha "$path") == "$want" ]] || die "changed $path"
        fi
        sha256sum -- "$path" >>inputs.sha256
    done
    digest=$(sha "$dir/proof.txt")
    echo "replaying $name" >&2
    start=$(date +%s%N)
    PATH=/nonexistent ./reader "$dir" "$digest" "${extra[@]}" >"$name.tmp" 2>"$name.cost" || die "$name failed"
    mv "$name.tmp" "$name.tsv"
    printf '%s\t%s\t%s\t%s\n' "$name" "$dir" "$(cat "$name.cost")" "$(( $(date +%s%N)-start ))" >> costs.tsv
}
capture d1early "$r/portfolio/trials/d1/early/portfolios/run"
capture d1retained "$r/portfolio/trials/d1/retained/portfolios/run"
capture d1both "$r/d1both"
capture d4portfolio "$r/d4portfolio"
capture d4early "$v/banks/d4/early/run"
capture d4native "$r/d4native"
capture d4historical "$o"
capture d4prior "$v/continue-d4/run"
for name in d4transfer d4integrated d4late d4combined;do capture "$name" "$r/$name";done
sha256sum --quiet -c inputs.sha256
sha256sum -- reader *.tsv inputs.sha256 > verified.sha256
