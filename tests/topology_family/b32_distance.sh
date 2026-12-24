#!/usr/bin/env bash
# Exhaustive two-move audit and named multi-stem three-move certificates.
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
obs="$src19/enrichment/obs.txt"
old="$src30/enrichment/full/restricted.tsv"
g="$src31/enrichment/full/restricted.tsv"
total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A31-B31/b31-enrich-result.tsv")
old_total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A30-B30/b30-enrich-result.tsv")
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$src19" && sha256sum --quiet --check)
for stage in 30 31; do
    source_dir="src$stage"
    awk -F'\t' '$1=="full/restricted.tsv"{print $2 "  " $1}' "$pub/A$stage-B$stage/b$stage-enrich-pins.tsv" |
        (cd "${!source_dir}/enrichment" && sha256sum --quiet --check)
done
for stage in 24 27 28 29 30 31; do
    source_dir="src$stage"
    (cd "${!source_dir}" && sha256sum --quiet --check "$pub/A$stage-B$stage/d10-distance-pins.sha256")
done
if [[ $mode == run ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
verify() {
    local pins="$pub/A32-B32/d10-distance-pins.sha256"
    cmp "$pins" "$out/d10-distance-pins.sha256"
    sed 's@  distance/@  @' "$pins" | (cd "$out" && sha256sum --quiet --check)
    python3 -B "$here/b32_distance_report.py" "$out" "$root" --check
}
if [[ $mode == check ]]; then verify; exit 0; fi
command -v zstd >/dev/null
build() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
# The three raw readers share one temporary compressed snapshot.
B28_SERIAL=1 bash "$here/b28_distance_two.sh" "$out" "$obs" "$g" "$total" >"$out/two.log" 2>&1
build b22_distance_adjacent adjacent
for name in control gate frontier optional; do build "b27_distance_$name" "$name"; done
build b28_distance_donors donors
for name in menu chain cost literal product_control; do build "b29_distance_$name" "$name"; done
build b31_distance_reuse reuse
build b31_distance_delta delta

count() { tail -n1 "$1" | cut -f3; }
a=$src27
b=$src28/distance
d=$src29/distance
e=$src30/distance
f=$src31/distance
R=$a/distance/16995-old.tsv
X=$b/graft/47256-new.tsv
W=$b/double/9387-new.tsv
Z=$b/double/1436-new.tsv
P=$b/triple/9899-new.tsv
N=$d/second/17337-all.tsv
M=$e/plan/18444-all.tsv
K=$f/plan/17253-all.tsv
D=$f/plan/24492-all.tsv
E=$f/next/all.tsv
U=$out/first/25818-all.tsv
F=$out/fixed/reverse.tsv
G=$out/plan/31926-all.tsv

# Price the two individually exported proposals before rebuilding the
# combined prefix. Their active grammars must agree byte for byte.
mkdir "$out/probe"
for i in 25818 18939; do
    p="$out/probe/$i"; mkdir "$p"
    m=$(awk -v j="$i" '$1==j{print $4}' "$f/next/active.tsv")
    o="$f/next/$i-old.tsv"; n="$f/next/$i-new.tsv"
    args=("$m" "$o" "$(count "$o")" "$n" "$(count "$n")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    cmp "$p/gate.tsv" "$f/next/$i-gate.tsv"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    "$out/literal" "$obs" "${args[@]}" >"$p/literal.tsv" 2>"$p/literal.log"
done

"$out/menu" "$K" "$(count "$K")" "$g" "$total" >"$out/K-candidates.tsv"
"$out/cost" "$K" "$(count "$K")" "$g" "$total" "$out/K-candidates.tsv" 1530 4301 7458 32389 26220 326032 >"$out/K-costs.tsv"
mkdir "$out/first"
p="$out/first"
"$out/chain" "$K" "$(count "$K")" "$old" "$old_total" "$p" execute 18939 62466 25818 113155 >"$p/active.tsv"
U="$p/25818-all.tsv"
for i in 18939 25818; do
    for side in old new; do cmp "$p/$i-$side.tsv" "$f/next/$i-$side.tsv"; done
done
"$out/menu" "$U" "$(count "$U")" "$old" "$old_total" >"$out/U-legacy.tsv"
"$out/menu" "$U" "$(count "$U")" "$g" "$total" >"$out/U-candidates.tsv"
"$out/cost" "$U" "$(count "$U")" "$g" "$total" "$out/U-candidates.tsv" 1600 4301 8130 32389 28935 326032 >"$out/U-costs.tsv"
"$out/cost" "$U" "$(count "$U")" "$old" "$old_total" "$out/U-legacy.tsv" 1600 4301 8130 32389 28935 325916 >"$out/U-legacy-costs.tsv"
mkdir "$out/current" "$out/fixed" "$out/legacy" "$out/reverse"
"$out/chain" "$K" "$(count "$K")" "$g" "$total" "$out/current" final 25818 113253 18939 62466 >"$out/current/reverse.count"
cmp "$out/current/reverse.tsv" "$U"
"$out/chain" "$K" "$(count "$K")" "$g" "$total" "$out/reverse" final 26220 326032 7458 32389 1530 4301 25818 113253 18939 62466 >"$out/reverse/reverse.count"
"$out/chain" "$U" "$(count "$U")" "$old" "$old_total" "$out/legacy" final 1600 4301 8130 32389 28935 325916 >"$out/legacy/reverse.count"
"$out/chain" "$U" "$(count "$U")" "$g" "$total" "$out/fixed" final 1600 4301 8130 32389 28935 326032 >"$out/fixed/reverse.count"
cmp "$out/fixed/reverse.count" "$out/reverse/reverse.count"
test "$(count "$E")" = "$(count "$out/legacy/reverse.tsv")"

# Test nine pairwise crossing choices, then a 93-tip offer on its
# updated exterior. Recompute the anchor order on that exact prefix.
build b32_distance_batch batch-build
mkdir "$out/batch"
"$out/batch-build" "$U" "$(count "$U")" "$g" "$total" "$out/batch" >"$out/batch/active.tsv"
H="$out/batch/28502-all.tsv"
"$out/menu" "$H" "$(count "$H")" "$g" "$total" >"$out/H-candidates.tsv"
mkdir "$out/plan"
items=(1669 4301 8797 32389 31926 326032)
"$out/chain" "$H" "$(count "$H")" "$g" "$total" "$out/plan" plan "${items[@]}" >"$out/edges.tsv"
python3 -B "$here/b29_distance_order.py" "$out/edges.tsv" >"$out/order.txt"
ordered=()
reverse=()
while read -r i image; do
    ordered+=("$i" "$image")
    reverse=("$i" "$image" "${reverse[@]}")
done <"$out/order.txt"
"$out/chain" "$H" "$(count "$H")" "$g" "$total" "$out/plan" execute "${ordered[@]}" >"$out/plan/active.tsv"
"$out/chain" "$H" "$(count "$H")" "$g" "$total" "$out/plan" final "${reverse[@]}" >"$out/plan/reverse.count"
cmp "$out/plan/reverse.tsv" "$out/plan/31926-all.tsv"
"$out/cost" "$H" "$(count "$H")" "$g" "$total" "$out/H-candidates.tsv" "${items[@]}" >"$out/H-costs.tsv"
pre="$out/batch"
while read -r i image n m rest; do
    p="$pre/$i"; mkdir "$p"
    o="$pre/$i-old.tsv"; v="$pre/$i-new.tsv"
    args=("$m" "$o" "$(count "$o")" "$v" "$(count "$v")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    "$out/literal" "$obs" "${args[@]}" >"$p/literal.tsv" 2>"$p/literal.log"
done < <(tail -n +2 "$pre/active.tsv")
pre="$out/plan"
while read -r i image n m rest; do
    p="$pre/$i"; mkdir "$p"
    o="$pre/$i-old.tsv"; v="$pre/$i-new.tsv"
    args=("$m" "$o" "$(count "$o")" "$v" "$(count "$v")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    "$out/frontier" "$obs" "$m" "$o" "$(count "$o")" "$p" >"$p/frontier.tsv" 2>"$p/frontier.log"
    "$out/optional" "$obs" "${args[@]}" "$p" >"$p/optional.tsv" 2>"$p/optional.log"
done < <(tail -n +2 "$pre/active.tsv")
while read -r i x; do
    m=$(awk -v j="$i" '$1==j{print $4}' "$out/plan/active.tsv")
    prior="$f/plan/$x-new.tsv"
    fresh="$out/plan/$i-new.tsv"
    "$out/reuse" "$obs" "$m" "$f/plan/$x" "$prior" "$(count "$prior")" "$out/plan/$i" "$fresh" "$(count "$fresh")" \
        >"$out/plan/$i/reuse.tsv" 2>"$out/plan/$i/reuse.log"
done <<'PAIRS'
1669 1484
8797 6855
31926 24492
PAIRS

# Isolate 18939 with B30 donors. Check the incremental calculation
# against a direct exterior and mixed evaluation at the first anchor.
p="$out/isolated"; mkdir "$p"
"$out/chain" "$K" "$(count "$K")" "$old" "$old_total" "$p" execute 18939 62466 1530 4301 >"$p/active.tsv"
for side in old new all; do cmp "$p/18939-$side.tsv" "$out/first/18939-$side.tsv"; done
m=$(awk '$1==1530{print $4}' "$p/active.tsv")
mark=$(awk '$1==18939{print $4}' "$p/active.tsv")
o="$p/1530-old.tsv"
v="$p/1530-new.tsv"
args=("$m" "$o" "$(count "$o")" "$v" "$(count "$v")")
"$out/gate" "$obs" 1530 "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
"$out/frontier" "$obs" "$m" "$o" "$(count "$o")" "$p" >"$p/frontier.tsv" 2>"$p/frontier.log"
"$out/optional" "$obs" "${args[@]}" "$p" >"$p/optional.tsv" 2>"$p/optional.log"
args=()
for prefix in "$f/plan/1484" "$p/1530"; do
    for side in old new; do
        file="$prefix-$side.tsv"
        args+=("$file" "$(count "$file")")
    done
done
"$out/delta" "$obs" "$m" "$mark" "$f/plan/1484" "${args[@]}" "$p" >"$p/delta.tsv" 2>"$p/delta.log"

# Export the five remaining right gates, the four aliases of the best
# reopened offer per exterior product, and the 92-tip comparison.
mkdir "$out/next"
while read -r i image; do
    p="$out/next/$i"; mkdir "$p"
    "$out/chain" "$H" "$(count "$H")" "$g" "$total" "$p" probe "$i" "$image" >"$p/active.tsv"
    m=$(awk -v j="$i" '$1==j{print $4}' "$p/active.tsv")
    o="$p/$i-old.tsv"; v="$p/$i-new.tsv"
    "$out/gate" "$obs" "$i" "$m" "$o" "$(count "$o")" "$v" "$(count "$v")" >"$p/gate.tsv" 2>"$p/gate.log"
done <<'PAIRS'
14469 59201
31397 113169
31503 113232
31518 113249
31522 113252
21930 62087
21931 62087
21932 62087
21933 62087
31491 113225
PAIRS

# Bound the larger crossing menus and audit all named intersections.
build b32_distance_joint joint
"$out/joint" "$U" "$(count "$U")" "$g" "$total" "$out/U-costs.tsv" >"$out/interactions.tsv"
python3 -B "$here/b32_distance_cross.py" "$out"
build b32_distance_projection project
mkdir "$out/projection"
"$out/project" "$U" "$(count "$U")" "$g" "$total" "$G" "$(count "$G")" "$out/selected.tsv" "$out/projection" >"$out/projection.tsv"
python3 -B "$here/b32_distance_growth.py" "$out"
p="$out/projection"
"$out/project" "$H" "$(count "$H")" "$g" "$total" "$G" "$(count "$G")" "$out/next/selected.tsv" "$out/next" \
    "$p/nine.tsv" "$(count "$p/nine.tsv")" "$p/full.tsv" "$(count "$p/full.tsv")" >"$out/next/projection.tsv"
build b32_distance_overlap overlap
args=()
append() { args+=("$1" "$(count "$1")"); }
for file in "$old" "$g" "$K" "$D" "$E" "$F"; do append "$file"; done
for pre in "$out/first" "$out/batch" "$out/plan"; do
    while read -r i image n m rest; do
        args+=("$m")
        for side in old new all; do append "$pre/$i-$side.tsv"; done
    done < <(tail -n +2 "$pre/active.tsv")
done
for file in "$src24/distance/1000-10.tsv" "$src24/distance/2000-14.tsv" "$a/distance/panel-34.tsv" \
            "$R" "$X" "$W" "$Z" "$P" "$N" "$M" "$K" "$D" "$E" "$U" "$H" "$F" \
            "$out/current/reverse.tsv" "$out/legacy/reverse.tsv" "$out/reverse/reverse.tsv" "$out/plan/reverse.tsv" \
            "$out/projection/priced.tsv" "$out/projection/nine.tsv" "$out/projection/full.tsv"; do append "$file"; done
"$out/overlap" "$out/marked.tsv" "$out/history.tsv" "$out/parents.tsv" "${args[@]}" >"$out/overlap.tsv"
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$here/b27_distance_control.py" "$out/control" "$out/sankoff.tsv" 2>"$out/control.log"
reject() {
    local name=$1 expected=$2
    if "$out/batch-build" "$U" "$(count "$U")" "$g" "$total" "$out/batch" "$name" >/dev/null 2>"$out/$name.log"; then
        echo "accepted damaged substitution $name" >&2
        exit 1
    fi
    grep -Fxq "$expected" "$out/$name.log"
}
reject nested 'B32 patch: noncrossing batch'
reject swap 'B32 patch: repeated state or mismatched span'
reject repeat 'B32 patch: repeated state or mismatched span'
if "$out/chain" "$U" "$(count "$U")" "$g" "$total" "$out/batch" plan 17068 60803 19014 61699 >/dev/null 2>"$out/restricted.log"; then
    echo "expected prior disjoint planner to reject crossing clades" >&2
    exit 1
fi
grep -Fxq 'B29 patch: intersecting grafts' "$out/restricted.log"
"$out/product_control" "$U" "$(count "$U")" >"$out/product-control.tsv"

python3 -B "$here/b32_distance_report.py" "$out" "$root"
verify
