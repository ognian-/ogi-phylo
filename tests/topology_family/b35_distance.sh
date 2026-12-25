#!/usr/bin/env bash
# B35 raw B34 audit, staged growth and timed conflict certificates.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
pub="$here/../../publication"
usage() { printf 'Usage: %s [--check] OUTDIR RESULTS_ROOT\n' "$0" >&2; }
if [[ ${1:-} == --help ]]; then usage; exit 0; fi
mode=run
if [[ ${1:-} == --check ]]; then mode=check; shift; fi
if [[ $# != 2 || $(basename -- "$1") != distance ]]; then usage; exit 2; fi
root=$(realpath -e -- "$2")
src19="$root/larch3-A19-B19.eMcgLgLA"
src24="$root/larch3-A24-B24.zSsgzIxi"
src27="$root/larch3-A27-B27.vrbzyRru"
src28="$root/larch3-A28-B28.6yV6R34x"
src29="$root/larch3-A29-B29.mhdFDpuN"
src30="$root/larch3-A30-B30.H0IyfLus"
src31="$root/larch3-A31-B31.hrSfmI5A"
src32="$root/larch3-A32-B32.KvjqtxmH"
src33="$root/larch3-A33-B33.E0k2xWC6"
src34="$root/larch3-A34-B34.5CDG4dw9"
obs="$src19/enrichment/obs.txt"
old="$src33/enrichment/full/restricted.tsv"
g="$src34/enrichment/full/restricted.tsv"
old_total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A33-B33/b33-enrich-result.tsv")
total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A34-B34/b34-enrich-result.tsv")
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$src19" && sha256sum --quiet --check)
for stage in 33 34; do
    source_dir="src$stage"
    awk -F'\t' '$1=="full/restricted.tsv"{print $2 "  " $1}' "$pub/A$stage-B$stage/b$stage-enrich-pins.tsv" |
        (cd "${!source_dir}/enrichment" && sha256sum --quiet --check)
done
for stage in 24 27 28 29 30 31 32 33 34; do
    source_dir="src$stage"
    (cd "${!source_dir}" && sha256sum --quiet --check "$pub/A$stage-B$stage/d10-distance-pins.sha256")
done
if [[ $mode == run ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
verify() {
    local pins="$pub/A35-B35/d10-distance-pins.sha256"
    cmp "$pins" "$out/d10-distance-pins.sha256"
    sed 's@  distance/@  @' "$pins" | (cd "$out" && sha256sum --quiet --check)
    python3 -B "$here/b35_distance_report.py" "$out" "$root" --check
    sed 's@  distance/@  @' "$out/d10-distance-clocks.sha256" | (cd "$out" && sha256sum --quiet --check)
}
if [[ $mode == check ]]; then verify; exit 0; fi
command -v zstd >/dev/null
build() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
# The three raw readers share one temporary compressed snapshot.
B28_SERIAL=1 bash "$here/b28_distance_two.sh" "$out" "$obs" "$g" "$total" >"$out/two.log" 2>&1
t=$here
build b22_distance_adjacent adjacent
for name in control gate frontier; do build "b27_distance_$name" "$name"; done
build b28_distance_donors donors
for name in menu chain cost product_control; do build "b29_distance_$name" "$name"; done
build b35_distance_price price
build b34_distance_ports ports
compile35(){ g++ -std=c++20 -O2 -march=native -Wall -Wextra -Werror "$t/$1.cpp" -lgmpxx -lgmp -o "$out/$2"; }
compile35 b33_distance_joint joint
compile35 b35_distance_batch batch-build
compile35 b35_distance_overlap overlap
compile35 b35_distance_projection project
count() { tail -n1 "$1" | cut -f3; }
a=$src27
b=$src28/distance
d=$src29/distance
e=$src30/distance
prev=$src31/distance
f=$src32/distance
R=$a/distance/16995-old.tsv
X=$b/graft/47256-new.tsv
W=$b/double/9387-new.tsv
Z=$b/double/1436-new.tsv
P=$b/triple/9899-new.tsv
N=$d/second/17337-all.tsv
M=$e/plan/18444-all.tsv
s=$src33/distance
V=$s/batch/21933-all.tsv
h=$src34/distance
D=$h/batch/34608-all.tsv
T=$h/batch/34143-all.tsv
pair=$out/duo
B=$out/batch
A=$pair/38233-all.tsv
G=$B/38233-all.tsv
U=$B/37653-all.tsv
"$out/menu" "$T" "$(count "$T")" "$g" "$total" >"$out/T-candidates.tsv"
# Resolve source labels against the current donor population.
targets() {
   local p=$1 i a
   shift
   for i in "$@"; do
        a=$(awk -v x="$i" '$1==x{print $2}' "$p")
        [[ $a =~ ^[0-9]+$ ]]
        echo "$i"; echo "$a"
   done
}
mapfile -t cuts < <(targets "$out/T-candidates.tsv" 1810 10142 38233)
mapfile -t selected < <(targets "$out/T-candidates.tsv" 32415 37765)
test "${#cuts[@]}" == 6; test "${#selected[@]}" == 4
mkdir "$pair"
"$out/chain" "$T" "$(count "$T")" "$g" "$total" "$pair" execute "${selected[@]}" "${cuts[@]}" >"$pair/active.tsv"
cmp "$pair/32415-old.tsv" "$h/next/32415-old.tsv"
"$out/chain" "$T" "$(count "$T")" "$g" "$total" "$pair" plan "${selected[@]}" "${cuts[@]}" >"$pair/plan.tsv"
mkdir "$B"
"$out/batch-build" "$T" "$(count "$T")" "$g" "$total" "$B" >"$B/active.tsv"
for x in 32415 37765; do
    for side in old new all; do cmp "$B/$x-$side.tsv" "$pair/$x-$side.tsv"; done
done
cmp <(cut -f1-11 "$B/active.tsv"|head -3) <(head -3 "$pair/active.tsv")

# Full anchor frontiers in both contexts.
frontier() {
  local where="$1" i m p o v
  for i in 1810 10142 38233; do
    echo "$where/$i"
    m=$(awk -v i="$i" '$1==i{print $4}' "$where/active.tsv")
    p="$where/$i"; mkdir "$p"; o="$where/$i-old.tsv"; v="$where/$i-new.tsv"
    args=("$m" "$o" "$(count "$o")" "$v" "$(count "$v")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    time "$out/frontier" "$obs" "$m" "$o" "$(count "$o")" "$p" >"$p/frontier.tsv" 2>"$p/frontier.log"
    tail -1 "$p/frontier.tsv"
  done
}
frontier "$pair"
frontier "$B"

# Synthetic controls, cold measurements and original exact replay.
python3 -B "$t/b34_distance_controls.py" "$out"
"$out/price" --controls "$out"
bad="$out/control-damaged"
mkdir "$bad"
awk -F'\t' 'BEGIN{OFS="\t"} $1==4{$10=628} {print}' "$out/control-input.tsv" >"$bad/control-input.tsv"
if "$out/price" --controls "$bad" > /dev/null 2>"$out/control-damaged.log"; then
    echo "expected rejection of altered answer" >&2
    exit 1
fi
grep -Fxq 'B35 mixed proof: wrong control minimum' "$out/control-damaged.log"
rm -- "$bad/control-input.tsv" "$bad/control-rules.tsv" "$bad/support-tests.tsv"
rmdir "$bad"
price_step() {
    local where="$1" i="$2" mode="$3" m p o v name
    echo "$where/$i $mode"
    m=$(awk -v i="$i" '$1==i{print $4}' "$where/active.tsv")
    p="$where/$i"; o="$where/$i-old.tsv"; v="$where/$i-new.tsv"
    args=("$m" "$o" "$(count "$o")" "$v" "$(count "$v")")
    if [[ $mode == literal ]]; then
        mkdir "$p"; name=literal
        "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
        "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    else
        test -s "$p/frontier.tsv"; name=optional
    fi
    time "$out/price" "$obs" "${args[@]}" "$p" "$mode" >"$p/$name.tsv" 2>"$p/$name.log"
    tail -1 "$p/$name.tsv"|cut -f1,4-
    "$out/ports" "$p/conflicts.tsv" >"$p/ports.tsv"
    wc -l "$p/conflicts.tsv"
}
price_step "$pair" 1810 anchor
for i in 32415 37765; do price_step "$pair" "$i" literal; done
for i in 10142 38233; do price_step "$pair" "$i" anchor; done
for i in 16454 37653; do price_step "$B" "$i" literal; done
for i in 1810 10142 38233; do price_step "$B" "$i" anchor; done

# Physical intersections with the historical projections and all starts.
mkdir "$out/probe"
for i in 16454 37653; do
    image=$(awk -v i="$i" '$1==i{print $2}' "$B/active.tsv")
    "$out/chain" "$T" "$(count "$T")" "$g" "$total" "$out/probe" probe "$i" "$image" >"$out/probe/$i.tsv"
done
mkdir "$out/prior"
"$out/project" "$out" legacy "$h" "$V" "$(count "$V")" "$T" "$(count "$T")" "$old" "$old_total" >"$out/prior.tsv"
args=()
append() { args+=("$1" "$(count "$1")"); }
E=$out/prior/T-pair.tsv; L=$out/prior/T-small.tsv
O=$out/prior/T-optimum.tsv; V34=$out/prior/V-optimum.tsv
for file in "$old" "$g" "$T" "$D" "$E" "$L" "$A" "$G"; do append "$file"; done
for path in "$pair" "$B"; do
    while read -r i image n m rest; do
        if [[ $path == "$B" && ($i == 32415 || $i == 37765) ]]; then continue; fi
        args+=("$m")
        for side in old new all; do append "$path/$i-$side.tsv"; done
    done < <(tail -n +2 "$path/active.tsv")
done
append "$h/next/32415-new.tsv"
for k in "$h/next/37765" "$out/probe/16454" "$out/probe/37653" "$h/batch/1739" "$h/batch/9469" "$h/batch/34608"; do
    for side in old new; do append "$k-$side.tsv"; done
done
for file in "$src24/distance/1000-10.tsv" "$src24/distance/2000-14.tsv" \
          "$a/distance/panel-34.tsv" "$R" "$X" "$W" "$Z" "$P" "$N" "$M" "$prev/plan/24492-all.tsv" \
          "$f/plan/31926-all.tsv" "$s/batch/31926-all.tsv" "$D" "$h/pair/34608-all.tsv" "$E" "$L" "$O" "$V34" "$A" "$G"; do
    append "$file"
done
"$out/overlap" "$out" "${args[@]}" >"$out/overlap.tsv"
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$t/b27_distance_control.py" "$out/control" "$out/sankoff.tsv" 2>"$out/control.log"
reject() {
    local name=$1 expected=$2
    if "$out/batch-build" "$T" "$(count "$T")" "$g" "$total" "$B" "$name" >/dev/null 2>"$out/$name.log"; then
        echo "accepted damaged substitution $name" >&2
        exit 1
    fi
    grep -Fxq "$expected" "$out/$name.log"
}
reject nested 'B35 batch: noncrossing right spans'
reject swap 'B35 batch: repeated state or mismatched span'
reject repeat 'B35 batch: repeated state or mismatched span'
if "$out/chain" "$T" "$(count "$T")" "$g" "$total" "$B" plan 37765 113485 16454 59162 >/dev/null 2>"$out/restricted.log"; then
    echo "expected prior disjoint planner to reject crossing clades" >&2
    exit 1
fi
grep -Fxq 'B29 patch: intersecting grafts' "$out/restricted.log"
"$out/product_control" "$U" "$(count "$U")" >"$out/product-control.tsv"

# Reselect cuts on both prefixes and test the leading U pair.
"$out/menu" "$U" "$(count "$U")" "$g" "$total" >"$out/U-candidates.tsv"
python3 -B "$t/b35_distance_screen.py" "$out" setup >"$out/anchors.txt"
for label in T U; do
    path=${!label}
    mapfile -t cuts < <(awk -v tag="$label" '$1==tag{print $2;print $3}' "$out/anchors.txt")
    mapfile -t seed < <(awk -v tag="$label-seeds" '$1==tag{print $2;print $3}' "$out/anchors.txt")
    test "${#cuts[@]}" == 6; test "${#seed[@]}" == 2
    "$out/cost" "$path" "$(count "$path")" "$g" "$total" "$out/$label-candidates.tsv" "${cuts[@]}" >"$out/$label-costs.tsv"
    "$out/joint" "$path" "$(count "$path")" "$g" "$total" "$out/$label-costs.tsv" "${seed[@]}" "$out/anchors.txt" "$label" >"$out/$label-interactions.tsv"
done
python3 -B "$t/b35_distance_screen.py" "$out" "$h"
args=()
for file in "$T" "$U" "$old" "$g" "$D" "$E" "$L" "$A" "$G" "$O" "$V34"; do append "$file"; done
"$out/project" "$out" fresh "${args[@]}" >"$out/projection.tsv"
mapfile -t next < <(awk '$1=="U-pair" && ($2=="left" || $2=="right"){print $3;print $4}' "$out/U-selected.tsv")
mapfile -t cuts < <(awk '$1=="U"{print $2;print $3}' "$out/anchors.txt")
test "${#next[@]}" == 4; test "${#cuts[@]}" == 6
p="$out/next"; mkdir "$p"
"$out/chain" "$U" "$(count "$U")" "$g" "$total" "$p" plan "${next[@]}" "${cuts[@]}" >"$p/plan.tsv"
"$out/chain" "$U" "$(count "$U")" "$g" "$total" "$p" probe "${next[@]}" >"$p/active.tsv"
while read -r i image n m rest; do
    o="$p/$i-old.tsv"; v="$p/$i-new.tsv"
    "$out/gate" "$obs" "$i" "$m" "$o" "$(count "$o")" "$v" "$(count "$v")" >"$p/$i-gate.tsv" 2>"$p/$i-gate.log"
done < <(tail -n +2 "$p/active.tsv")
python3 -B "$t/b35_distance_report.py" "$out" "$root"
verify
