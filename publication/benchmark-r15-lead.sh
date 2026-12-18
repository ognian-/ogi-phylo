#!/usr/bin/env bash
# No pricing calls. Feed the generator only the verified base and captured
# opening slate. Compare later events only after sealing the candidate rows.
set -euo pipefail
export LC_ALL=C
if (( $# < 3 || $# > 5 )); then
    echo 'usage: benchmark-r15-lead.sh NINJA_BUILD R15_ARCHIVE NEW_DIR [run|collect] [main|cursors|produce]' >&2
    exit 1
fi
case ${4:-run} in run|collect) ;; *) exit 2 ;; esac
case ${5:-main} in main) extra=() ;; cursors|produce) extra=("$5") ;; *) exit 2 ;; esac
here=$(cd "$(dirname "$0")" && pwd)
build=$(realpath -e -- "$1")
base=$(realpath -e -- "$2/growth/d4-base")
frozen=$(realpath -e -- "$2/growth/d4-frozen")
archive=$(realpath -e -- "$2")
if [[ ${4:-run} != collect ]]; then mkdir -- "$3"; fi
out=$(realpath -e -- "$3")
cd "$build"
compiler=$(sed -n 's/^CMAKE_CXX_COMPILER:[^=]*=//p' CMakeCache.txt)
mapfile -t args < <(awk '
    /^build .*topology_certify_widen.cpp.o:/ {active=1; next}
    /^build / {active=0}
    active && /^  (DEFINES|FLAGS|INCLUDES) = / {for(i=3;i<=NF;i++) print $i}
' build.ninja)
libs=(liblarch3_runtime.a liblarch3_core.a libogi/common/libogi_io.a libogi/common/libogi_memory.a
      ckit/libckit_grammar.a ckit/libckit_core.a)
opening() { awk '$1=="F"&&$2>0{exit 1} $2==0&&($1=="D"||$1=="M")' "$frozen/HISTORY.tsv"; }
src=$here/benchmark-r15-lead.cpp
if [[ ${4:-run} != collect ]]; then
    opening > "$out/f0.tsv"
    "$compiler" "${args[@]}" -O1 "$src" -Wl,--gc-sections -nodefaultlibs -Wl,-z,defs,-z,now,--no-undefined \
        "${libs[@]}" -lgcc -lc -o "$out/lead"
    "$out/lead" "$base" "$out/f0.tsv" "$out/sweeps.tsv" "${extra[@]}" > "$out/offers.tsv" 2> "$out/read.log"
else
    opening | cmp - "$out/f0.tsv"
fi
files=(lead f0.tsv sweeps.tsv offers.tsv read.log)
if [[ ${5:-main} != cursors ]]; then
    gawk -f "$here/benchmark-r15-lead-bank.awk" "$frozen/HISTORY.tsv" "$out/offers.tsv" "$frozen/BANK1" > "$out/BANK1.new"
    if [[ -e "$out/BANK1" ]]; then
        cmp "$out/BANK1" "$out/BANK1.new"
        rm -- "$out/BANK1.new"
    else
        mv -- "$out/BANK1.new" "$out/BANK1"
    fi
    files+=(BANK1)
fi
(cd "$out" && sha256sum -- "${files[@]}" > frozen.sha256)
sha256sum -- "$compiler" "$src" "$here"/benchmark-r15-lead{.sh,.awk,-bank.awk} "$here/../src/topology_certify_widen.cpp" \
    "${libs[@]}" "$base"/{source.pb,proof.txt,discovery.bin} "$frozen"/{BANK1,HISTORY.tsv} > "$out/inputs.sha256"
if [[ ${5:-main} == produce ]]; then
    (cd "$out" && sha256sum --check frozen.sha256 && sha256sum -- *.sha256 "${files[@]}" > SHA256SUMS)
    cat "$out/read.log" "$out/sweeps.tsv"
    exit 0
fi
history="$archive/growth/d4-more/HISTORY.tsv"
sha256sum -- "$history" >> "$out/inputs.sha256"
awk -v detail="$out/targets.tsv" -f "$here/benchmark-r15-lead.awk" "$history" "$out/offers.tsv" > "$out/recovery.tsv"
if (( !${#extra[@]} )); then
    # Post-generation checks for this particular replay, including order.
    awk '$1=="R"&&$5==3&&$2>0{print $6,$11}' "$history" | cmp - <(
        awk '$1=="P"&&++n>48722 {
            printf "%s ",$3
            for(i=5;i<=NF;i+=2) printf "%s:%s%s",$i,$(i+1),(i+2>NF?ORS:",")
        }' "$out/BANK1"
    )
    awk '$1=="opening"{v[$3]=$4 ";" $5}
         $1=="pass"{if (($4 ";" $5)!=v[$3]) exit 1; ++pass}
         END{if (!pass || pass!=4*length(v)) exit 1}' "$out/offers.tsv"
fi
(cd "$out" && sha256sum --check frozen.sha256 && sha256sum -- *.sha256 recovery.tsv targets.tsv "${files[@]}" > SHA256SUMS)
cat "$out/read.log" "$out/sweeps.tsv" "$out/recovery.tsv"
