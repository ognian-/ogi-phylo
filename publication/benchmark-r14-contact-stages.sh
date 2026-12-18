#!/usr/bin/env bash
# Opening stage attribution. Reuse an existing Ninja build, read-only.
# An interrupted fit needs its captured first feedback frame.
set -euo pipefail
export LC_ALL=C
if (( $# < 4 || $# > 5 )); then
    echo 'usage: benchmark-r14-contact-stages.sh NINJA_BUILD R12 PAIRED_RUN NEW_DIR [FIRST_FRAME_CAPTURE]' >&2
    exit 1
fi
here=$(cd "$(dirname "$0")" && pwd)
build=$(realpath -e -- "$1")
old=$(realpath -e -- "$2/portfolio")
pair=$(realpath -e -- "$3")
parent=$old/trials/d1/retained/portfolios/run
control=$pair/control/run/HISTORY.tsv
if (( $# == 5 )); then
    contacts=$(realpath -e -- "$5")
    (cd "$pair" && sha256sum --check {control,contacts}/inputs.sha256)
else
    contacts=$pair/contacts/run/HISTORY.tsv
    [[ -s $contacts ]] || contacts=$pair/one/run/HISTORY.tsv
    (cd "$pair" && sha256sum --check SHA256SUMS && sha256sum --check frozen.sha256)
fi
mkdir -- "$4"
out=$(realpath -e -- "$4")
for arm in control contacts; do
    awk '$1=="F" && $2==0 || $1=="M" && $2==0 || $1=="D" && $2==0 && $4<10649' "${!arm}" > "$out/$arm.open.tsv"
    awk '$1=="F" && $2==1 {seen=1} END{exit !seen}' "${!arm}"
done
cmp "$out"/{control,contacts}.open.tsv
cd "$build"
compiler=$(sed -n 's/^CMAKE_CXX_COMPILER:[^=]*=//p' CMakeCache.txt)
mapfile -t args < <(awk '
    /^build .*topology_certify_bridge.cpp.o:/ {active=1; next}
    /^build / {active=0}
    active && /^  (DEFINES|FLAGS|INCLUDES) = / {for(i=3;i<=NF;i++) print $i}
' build.ninja)
libs=(liblarch3_runtime.a liblarch3_core.a libogi/common/libogi_io.a libogi/common/libogi_memory.a
      ckit/libckit_grammar.a ckit/libckit_core.a)
src=$here/benchmark-r14-contact-stages.cpp
sha256sum -- "$compiler" "$src" "$here/../src/topology_certify_bridge.cpp" "${libs[@]}" \
    "$parent"/{source.pb,proof.txt,discovery.bin} "$control" "$contacts" > "$out/inputs.sha256"
"$compiler" "${args[@]}" "$src" -Wl,--gc-sections -nodefaultlibs -Wl,-z,defs,-z,now,--no-undefined \
    "${libs[@]}" -lgcc -lc -o "$out/stages"
for arm in control contacts; do
    "$out/stages" "$parent" "$out/$arm.open.tsv" "$arm" - \
        > "$out/$arm.menu.tsv" 2> "$out/$arm.menu.log"
    # Check that every proposed physical panel appears in the actual
    # first-round additions. Ignore other rows from the ordinary menus.
    awk 'NR==FNR && $1=="R" && $2==1 && $5==4 {seen[$11]=1}
         NR!=FNR && FNR>1 {s="0:"$3;gsub(/,/,",0:",s); if (!seen[s "," $4]) exit 1}' \
        "${!arm}" "$out/$arm.menu.tsv"
done
(cd "$out" && sha256sum -- *.menu.tsv *.open.tsv > frozen.sha256)
sha256sum -- "$old/historical_q.tsv" "$here/benchmark-r14-contact-support.awk" >> "$out/inputs.sha256"
for arm in control contacts; do
    awk -v arm="$arm" -f "$here/benchmark-r14-contact-support.awk" \
        "${!arm}" "$old/historical_q.tsv" > "$out/$arm.support.tsv"
    "$out/stages" "$parent" "$out/$arm.open.tsv" "$arm" "$old/historical_q.tsv" \
        > "$out/$arm.tsv" 2> "$out/$arm.log"
    cmp "$out/$arm.menu.log" "$out/$arm.log"
done
awk 'BEGIN {OFS="\t"}
    NR==1 {printf "arm\trows"; for(i=5;i<=NF;i++)printf "\t%s",$i; print ""}
    FNR>1 {n[$1]++; for(i=5;i<=NF;i++)sum[$1,i]+=$i}
    END {for(k=1;k<=2;k++) {
        arm=k==1?"control":"contacts"; printf "%s\t%d",arm,n[arm]
        for(i=5;i<=NF;i++)printf "\t%d",sum[arm,i]; print ""
    }}' "$out"/{control,contacts}.tsv > "$out/summary.tsv"
(cd "$out" && sha256sum --check frozen.sha256 && sha256sum -- *.sha256 *.tsv *.log stages > SHA256SUMS)
cat "$out/summary.tsv"
