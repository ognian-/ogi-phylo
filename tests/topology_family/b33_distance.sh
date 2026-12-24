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
src32="$root/larch3-A32-B32.KvjqtxmH"
obs="$src19/enrichment/obs.txt"
old="$src31/enrichment/full/restricted.tsv"
g="$src32/enrichment/full/restricted.tsv"
total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A32-B32/b32-enrich-result.tsv")
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$src19" && sha256sum --quiet --check)
for stage in 31 32; do
    source_dir="src$stage"
    awk -F'\t' '$1=="full/restricted.tsv"{print $2 "  " $1}' "$pub/A$stage-B$stage/b$stage-enrich-pins.tsv" |
        (cd "${!source_dir}/enrichment" && sha256sum --quiet --check)
done
for stage in 24 27 28 29 30 31 32; do
    source_dir="src$stage"
    (cd "${!source_dir}" && sha256sum --quiet --check "$pub/A$stage-B$stage/d10-distance-pins.sha256")
done
if [[ $mode == run ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
verify() {
    local pins="$pub/A33-B33/d10-distance-pins.sha256"
    cmp "$pins" "$out/d10-distance-pins.sha256"
    sed 's@  distance/@  @' "$pins" | (cd "$out" && sha256sum --quiet --check)
    python3 -B "$here/b33_distance_report.py" "$out" "$root" --check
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
for name in control gate frontier optional; do build "b27_distance_$name" "$name"; done
build b28_distance_donors donors
for name in menu chain cost literal product_control; do build "b29_distance_$name" "$name"; done
build b31_distance_reuse reuse
build33(){ g++ -std=c++20 -O2 -march=native -Wall -Wextra -Werror "$t/$1.cpp" -lgmpxx -lgmp -o "$out/$2"; }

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
K=$f/batch/28502-all.tsv
D=$f/plan/31926-all.tsv
E=$f/next/reopened.tsv
F32=$f/projection/full.tsv
N32=$f/projection/nine.tsv
B=$out/batch
V=$B/21933-all.tsv
G=$B/31926-all.tsv

# Price the six proposed crossing changes on the previous exports.
# Verify byte equality with their actual active slices before use.
mkdir "$out/probe"
for i in 31491 14469 31397 31503 31518 31522; do
    p="$out/probe/$i"; mkdir "$p"; x="$f/next/$i"
    m=$(awk -v j="$i" '$1==j{print $4}' "$x/active.tsv")
    o="$x/$i-old.tsv"; v="$x/$i-new.tsv"
    args=("$m" "$o" "$(count "$o")" "$v" "$(count "$v")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    cmp "$p/gate.tsv" "$x/gate.tsv"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    time "$out/literal" "$obs" "${args[@]}" >"$p/literal.tsv" 2>"$p/literal.log"
done

# Four distinct contexts share one enlarged image. Recompute the full
# active exteriors after all six right changes and again at each anchor.
build33 b33_distance_batch batch-build
mkdir "$out/batch"
"$out/batch-build" "$K" "$(count "$K")" "$g" "$total" "$out/batch" >"$out/batch/active.tsv"
for i in 14469 31397 31503 31518 31522 31491; do
    for side in old new; do cmp "$out/batch/$i-$side.tsv" "$f/next/$i/$i-$side.tsv"; done
done
pre="$out/batch"
while read -r i image n m rest; do
    p="$pre/$i"; mkdir "$p"
    o="$pre/$i-old.tsv"; v="$pre/$i-new.tsv"
    args=("$m" "$o" "$(count "$o")" "$v" "$(count "$v")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    if [[ $n == 21 ]]; then
        time "$out/literal" "$obs" "${args[@]}" >"$p/literal.tsv" 2>"$p/literal.log"
    else
        time "$out/frontier" "$obs" "$m" "$o" "$(count "$o")" "$p" >"$p/frontier.tsv" 2>"$p/frontier.log"
        time "$out/optional" "$obs" "${args[@]}" "$p" >"$p/optional.tsv" 2>"$p/optional.log"
    fi
done < <(tail -n 7 "$pre/active.tsv")
for i in 1669 8797 31926; do
    m=$(awk -v j="$i" '$1==j{print $4}' "$out/batch/active.tsv")
    prior="$f/plan/$i-new.tsv"; fresh="$out/batch/$i-new.tsv"
    time "$out/reuse" "$obs" "$m" "$f/plan/$i" "$prior" "$(count "$prior")" "$out/batch/$i" "$fresh" "$(count "$fresh")" \
        "$out/batch/$i/changed.tsv" >"$out/batch/$i/reuse.tsv" 2>"$out/batch/$i/reuse.log"
done

# Cross-check containment and the effect of refreshing the donors.
build33 b33_distance_overlap overlap
args=()
append() { args+=("$1" "$(count "$1")"); }
for file in "$old" "$g" "$K" "$D" "$E" "$F32" "$N32" "$G"; do append "$file"; done
while read -r i image n m rest; do
    args+=("$m")
    for side in old new all; do append "$B/$i-$side.tsv"; done
done < <(tail -n +2 "$B/active.tsv")
for i in 21930 21931 21932 21933; do
    for side in old new; do append "$f/next/$i/$i-$side.tsv"; done
done
for file in "$src24/distance/1000-10.tsv" "$src24/distance/2000-14.tsv" \
          "$a/distance/panel-34.tsv" "$R" "$X" "$W" "$Z" "$P" "$N" "$M" "$prev/plan/24492-all.tsv" "$D" \
          "$E" "$F32" "$N32" "$G"; do append "$file"; done
"$out/overlap" "$out/marked.tsv" "$out/history.tsv" "$out/parents.tsv" "$out/aliases.tsv" "${args[@]}" >"$out/overlap.tsv"

# Evaluate the two-sided crossing menu before and after the ten changes.
"$out/menu" "$K" "$(count "$K")" "$g" "$total" >"$out/K-candidates.tsv"
"$out/cost" "$K" "$(count "$K")" "$g" "$total" "$out/K-candidates.tsv" 1669 4301 8797 32389 31926 326147 >"$out/K-costs.tsv"
"$out/menu" "$V" "$(count "$V")" "$g" "$total" >"$out/V-candidates.tsv"
"$out/cost" "$V" "$(count "$V")" "$g" "$total" "$out/V-candidates.tsv" 1739 4301 9469 32389 34608 326147 >"$out/V-costs.tsv"
cat >"$out/anchors.txt" <<'END'
K 1669 4301
K 8797 32389
K 31926 326147
V 1739 4301
V 9469 32389
V 34608 326147
END
build33 b33_distance_joint joint
"$out/joint" "$K" "$(count "$K")" "$g" "$total" "$out/K-costs.tsv" 21930 31491 "$out/anchors.txt" K >"$out/K-interactions.tsv"
"$out/joint" "$V" "$(count "$V")" "$g" "$total" "$out/V-costs.tsv" 29645 33903 "$out/anchors.txt" V >"$out/V-interactions.tsv"
python3 -B "$t/b33_distance_cross.py" "$out" "$f"
build33 b33_distance_projection project
mkdir "$out/projection"
for label in K V; do
    file=${!label}
    "$out/project" "$file" "$(count "$file")" "$g" "$total" "$G" "$(count "$G")" "$D" "$(count "$D")" \
        "$E" "$(count "$E")" "$F32" "$(count "$F32")" "$old" "$old_total" "$N32" "$(count "$N32")" \
        "$out/$label-selected.tsv" "$out/projection" >"$out/$label-projection.tsv"
done
cmp "$out/projection/priced.tsv" "$G"
build33 b33_distance_compare compare
args=()
for label in K-optimum V-optimum mapped pair small; do
    file="$out/projection/$label.tsv"
    args+=("$label" "$file" "$(count "$file")")
done
"$out/compare" "${args[@]}" >"$out/comparison.tsv"
p="$out/next"; mkdir "$p"
"$out/chain" "$V" "$(count "$V")" "$g" "$total" "$p" plan \
    29645 99926 33903 113205 1739 4301 9469 32389 34608 326147 >"$p/plan.tsv"
"$out/chain" "$V" "$(count "$V")" "$g" "$total" "$p" probe 29645 99926 33903 113205 >"$p/active.tsv"
while read -r i image n m rest; do
    o="$p/$i-old.tsv"; v="$p/$i-new.tsv"
    "$out/gate" "$obs" "$i" "$m" "$o" "$(count "$o")" "$v" "$(count "$v")" >"$p/$i-gate.tsv" 2>"$p/$i-gate.log"
done < <(tail -n +2 "$p/active.tsv")

# A damaged portfolio must fail before producing any active slices.
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$t/b27_distance_control.py" "$out/control" "$out/sankoff.tsv" 2>"$out/control.log"
reject() {
    local name=$1 expected=$2
    if "$out/batch-build" "$K" "$(count "$K")" "$g" "$total" "$out/batch" "$name" >/dev/null 2>"$out/$name.log"; then
        echo "accepted damaged substitution $name" >&2
        exit 1
    fi
    grep -Fxq "$expected" "$out/$name.log"
}
reject nested 'B33 patch: noncrossing choices'
reject swap 'B33 patch: repeated state or mismatched span'
reject repeat 'B33 patch: repeated state or mismatched span'
if "$out/chain" "$K" "$(count "$K")" "$g" "$total" "$out/batch" plan 14469 59201 31397 113269 >/dev/null 2>"$out/restricted.log"; then
    echo "expected prior disjoint planner to reject crossing clades" >&2
    exit 1
fi
grep -Fxq 'B29 patch: intersecting grafts' "$out/restricted.log"
"$out/product_control" "$V" "$(count "$V")" >"$out/product-control.tsv"

python3 -B "$t/b33_distance_report.py" "$out" "$root"
verify
