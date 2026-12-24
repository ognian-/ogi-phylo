#!/usr/bin/env bash
# B34 raw B33 audit, both proof orders and local conflict certificates.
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
obs="$src19/enrichment/obs.txt"
old="$src32/enrichment/full/restricted.tsv"
g="$src33/enrichment/full/restricted.tsv"
total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A33-B33/b33-enrich-result.tsv")
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$src19" && sha256sum --quiet --check)
for stage in 32 33; do
    source_dir="src$stage"
    awk -F'\t' '$1=="full/restricted.tsv"{print $2 "  " $1}' "$pub/A$stage-B$stage/b$stage-enrich-pins.tsv" |
        (cd "${!source_dir}/enrichment" && sha256sum --quiet --check)
done
for stage in 24 27 28 29 30 31 32 33; do
    source_dir="src$stage"
    (cd "${!source_dir}" && sha256sum --quiet --check "$pub/A$stage-B$stage/d10-distance-pins.sha256")
done
if [[ $mode == run ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
verify() {
    local pins="$pub/A34-B34/d10-distance-pins.sha256"
    cmp "$pins" "$out/d10-distance-pins.sha256"
    sed 's@  distance/@  @' "$pins" | (cd "$out" && sha256sum --quiet --check)
    python3 -B "$here/b34_distance_report.py" "$out" "$root" --check
}
if [[ $mode == check ]]; then verify; exit 0; fi
command -v zstd >/dev/null
build() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
# The three raw readers share one temporary compressed snapshot.
B28_SERIAL=1 bash "$here/b28_distance_two.sh" "$out" "$obs" "$g" "$total" >"$out/two.log" 2>&1
# Reserve pair/ for the two-intervention branch below.
mv -- "$out/pair" "$out/pair-reader"
t=$here
build b22_distance_adjacent adjacent
for name in control gate frontier; do build "b27_distance_$name" "$name"; done
build b28_distance_donors donors
for name in menu chain cost product_control; do build "b29_distance_$name" "$name"; done
build b34_distance_price price
build b34_distance_ports ports
build34(){ g++ -std=c++20 -O2 -march=native -Wall -Wextra -Werror "$t/$1.cpp" -lgmpxx -lgmp -o "$out/$2"; }
build34 b33_distance_joint joint
build34 b34_distance_batch batch-build
build34 b34_distance_overlap overlap
build34 b34_distance_projection project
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
D=$s/batch/31926-all.tsv
pair=$out/pair
flip=$out/flip
B=$out/batch
A=$pair/34608-all.tsv
G=$B/34608-all.tsv
T=$B/34143-all.tsv
cuts=(1739 4301 9469 32389 34608 326243)

# The first two changes are also run in isolation in reverse order.
"$out/menu" "$V" "$(count "$V")" "$g" "$total" >"$out/V-candidates.tsv"
mkdir "$pair" "$flip"
"$out/chain" "$V" "$(count "$V")" "$g" "$total" "$pair" execute 33903 113283 29645 100004 "${cuts[@]}" >"$pair/active.tsv"
"$out/chain" "$V" "$(count "$V")" "$g" "$total" "$flip" execute 29645 100004 33903 113283 >"$flip/active.tsv"
cmp "$pair/29645-all.tsv" "$flip/33903-all.tsv"
cmp "$pair/33903-old.tsv" "$s/next/33903-old.tsv"
cmp "$pair/33903-new.tsv" "$s/next/33903-new.tsv"
cmp "$flip/29645-old.tsv" "$s/next/29645-old.tsv"
"$out/chain" "$V" "$(count "$V")" "$g" "$total" "$pair" plan 33903 113283 29645 100004 "${cuts[@]}" >"$pair/plan.tsv"
mkdir "$B"
"$out/batch-build" "$V" "$(count "$V")" "$g" "$total" "$B" >"$B/active.tsv"
for x in 33903 29645; do
  for side in old new all; do cmp "$B/$x-$side.tsv" "$flip/$x-$side.tsv"; done
done
cmp <(cut -f1-11 "$B/active.tsv"|head -3) "$flip/active.tsv"

# Recompute the actual exteriors, ordinary controls and charged prices.
frontier() {
  local where="$1" i m p o v
  for i in 1739 9469 34608; do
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
    wc -l "$p/conflicts.tsv"
}
frontier "$pair"
frontier "$B"
price_step "$pair" 1739 anchor
for i in 33903 29645; do price_step "$pair" "$i" literal; done
for i in 29645 33903 15124 15440 15491 15519 33952 34005 34143; do price_step "$B" "$i" literal; done
for i in 9469 34608; do price_step "$pair" "$i" anchor; done
for i in 1739 9469 34608; do price_step "$B" "$i" anchor; done
for path in "$pair" "$B"; do
    while read -r i rest; do
        p="$path/$i"
        "$out/ports" "$p/conflicts.tsv" >"$p/ports.tsv"
    done < <(tail -n +2 "$path/active.tsv")
done
python3 -B "$t/b34_distance_controls.py" "$out"

# Compare the two source menus and physically rebuild all alternatives.
"$out/menu" "$T" "$(count "$T")" "$g" "$total" >"$out/T-candidates.tsv"
cat >"$out/anchors.txt" <<'END'
V 1739 4301
V 9469 32389
V 34608 326243
T 1810 4301
T 10142 32389
T 38233 326243
END
"$out/cost" "$V" "$(count "$V")" "$g" "$total" "$out/V-candidates.tsv" "${cuts[@]}" >"$out/V-costs.tsv"
"$out/cost" "$T" "$(count "$T")" "$g" "$total" "$out/T-candidates.tsv" 1810 4301 10142 32389 38233 326243 >"$out/T-costs.tsv"
"$out/joint" "$V" "$(count "$V")" "$g" "$total" "$out/V-costs.tsv" 29645 33903 "$out/anchors.txt" V >"$out/V-interactions.tsv"
"$out/joint" "$T" "$(count "$T")" "$g" "$total" "$out/T-costs.tsv" 32415 16454 "$out/anchors.txt" T >"$out/T-interactions.tsv"
python3 -B "$t/b34_distance_screen.py" "$out" "$s"
projection=$s/projection
E=$projection/pair.tsv; L=$projection/small.tsv; M33=$projection/mapped.tsv; O33=$projection/V-optimum.tsv
args=()
append() { args+=("$1" "$(count "$1")"); }
for file in "$old" "$g" "$V" "$D" "$E" "$L" "$A" "$G"; do append "$file"; done
for prefix in "$pair" "$B"; do
  while read -r i image n m rest; do
      args+=("$m")
      for side in old new all; do append "$prefix/$i-$side.tsv"; done
  done < <(tail -n +2 "$prefix/active.tsv")
done
append "$s/next/29645-new.tsv"
for i in 1669 8797 31926; do
    for side in old new; do append "$s/batch/$i-$side.tsv"; done
done
for file in "$src24/distance/1000-10.tsv" "$src24/distance/2000-14.tsv" \
          "$a/distance/panel-34.tsv" "$R" "$X" "$W" "$Z" "$P" "$N" "$M" "$prev/plan/24492-all.tsv" \
          "$f/plan/31926-all.tsv" "$D" "$E" "$L" "$M33" "$O33" "$projection/K-optimum.tsv" "$A" "$G"; do
    append "$file"
done
"$out/overlap" "$out" "${args[@]}" >"$out/overlap.tsv"
args=()
for file in "$V" "$T" "$old" "$g" "$D" "$E" "$L" "$A" "$G" "$M33" "$O33"; do append "$file"; done
"$out/project" "$out" "${args[@]}" >"$out/projection.tsv"
mapfile -t next < <(awk '$1=="T-pair" && ($2=="left" || $2=="right"){print $3;print $4}' "$out/T-selected.tsv")
test "${#next[@]}" == 4
p="$out/next"; mkdir "$p"
"$out/chain" "$T" "$(count "$T")" "$g" "$total" "$p" plan "${next[@]}" 1810 4301 10142 32389 38233 326243 >"$p/plan.tsv"
"$out/chain" "$T" "$(count "$T")" "$g" "$total" "$p" probe "${next[@]}" >"$p/active.tsv"
while read -r i image n m rest; do
    o="$p/$i-old.tsv"; v="$p/$i-new.tsv"
    "$out/gate" "$obs" "$i" "$m" "$o" "$(count "$o")" "$v" "$(count "$v")" >"$p/$i-gate.tsv" 2>"$p/$i-gate.log"
done < <(tail -n +2 "$p/active.tsv")

# Small independent controls and damaged inputs.
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$t/b27_distance_control.py" "$out/control" "$out/sankoff.tsv" 2>"$out/control.log"
reject() {
    local name=$1 expected=$2
    if "$out/batch-build" "$V" "$(count "$V")" "$g" "$total" "$B" "$name" >/dev/null 2>"$out/$name.log"; then
        echo "accepted damaged substitution $name" >&2
        exit 1
    fi
    grep -Fxq "$expected" "$out/$name.log"
}
reject nested 'B34 batch: noncrossing right spans'
reject swap 'B34 batch: repeated state or mismatched span'
reject repeat 'B34 batch: repeated state or mismatched span'
if "$out/chain" "$V" "$(count "$V")" "$g" "$total" "$B" plan 33903 113283 15124 59067 >/dev/null 2>"$out/restricted.log"; then
    echo "expected prior disjoint planner to reject crossing clades" >&2
    exit 1
fi
grep -Fxq 'B29 patch: intersecting grafts' "$out/restricted.log"
"$out/product_control" "$T" "$(count "$T")" >"$out/product-control.tsv"
python3 -B "$t/b34_distance_report.py" "$out" "$root"
verify
