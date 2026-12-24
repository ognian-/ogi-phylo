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
obs="$src19/enrichment/obs.txt"
old="$src29/enrichment/full/restricted.tsv"
g="$src30/enrichment/full/restricted.tsv"
total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A30-B30/b30-enrich-result.tsv")
old_total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A29-B29/b29-enrich-result.tsv")
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$src19" && sha256sum --quiet --check)
for stage in 29 30; do
    source_dir="src$stage"
    awk -F'\t' '$1=="full/restricted.tsv"{print $2 "  " $1}' "$pub/A$stage-B$stage/b$stage-enrich-pins.tsv" |
        (cd "${!source_dir}/enrichment" && sha256sum --quiet --check)
done
for stage in 24 27 28 29 30; do
    source_dir="src$stage"
    (cd "${!source_dir}" && sha256sum --quiet --check "$pub/A$stage-B$stage/d10-distance-pins.sha256")
done
if [[ $mode == run ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
verify() {
    local pins="$pub/A31-B31/d10-distance-pins.sha256"
    cmp "$pins" "$out/d10-distance-pins.sha256"
    sed 's@  distance/@  @' "$pins" | (cd "$out" && sha256sum --quiet --check)
    python3 -B "$here/b31_distance_report.py" "$out" "$root" --check
}
if [[ $mode == check ]]; then verify; exit 0; fi
command -v zstd >/dev/null
build() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
# The three raw readers share one temporary compressed snapshot.
B28_SERIAL=1 bash "$here/b28_distance_two.sh" "$out" "$obs" "$g" "$total" >"$out/two.log" 2>&1
build b22_distance_adjacent adjacent
for tool in control gate frontier optional; do build "b27_distance_$tool" "$tool"; done
for tool in donors local; do build "b28_distance_$tool" "$tool"; done
for tool in menu cost literal product_control; do build "b29_distance_$tool" "$tool"; done
build b29_distance_chain original
for tool in chain overlap reuse delta; do build "b31_distance_$tool" "$tool"; done
build b31_distance_panels panels-build

count() { tail -n1 "$1" | cut -f3; }
R="$src27/distance/16995-old.tsv"
X="$src28/distance/graft/47256-new.tsv"
W="$src28/distance/double/9387-new.tsv"
Z="$src28/distance/double/1436-new.tsv"
P="$src28/distance/triple/9899-new.tsv"
V="$src29/distance/second/13233-all.tsv"
N="$src29/distance/second/17337-all.tsv"
T="$src30/distance/plan/16115-all.tsv"
M="$src30/distance/plan/18444-all.tsv"
C="$src30/distance/residual/all_states.tsv"
U="$out/residual/10985-all.tsv"
J="$out/fresh/22163-all.tsv"

# Finish the old 36-tip states using B29 donors before any inherited
# stems change. Reopen the two 31-tip states with the fresh B30 donors.
"$out/menu" "$T" "$(count "$T")" "$old" "$old_total" >"$out/T-legacy.tsv"
mkdir "$out/residual"
cuts=()
for image in 58991 58992; do
  i=$(awk -v j="$image" '$2==j{print $1}' "$out/T-legacy.tsv")
  [[ $i =~ ^[0-9]+$ ]]
  cuts+=("$i" "$image")
done
"$out/original" "$T" "$(count "$T")" "$old" "$old_total" "$out/residual" execute "${cuts[@]}" >"$out/residual/active.tsv"
"$out/menu" "$U" "$(count "$U")" "$old" "$old_total" >"$out/U-legacy.tsv"
"$out/menu" "$U" "$(count "$U")" "$g" "$total" >"$out/U-candidates.tsv"
"$out/menu" "$V" "$(count "$V")" "$g" "$total" >"$out/V-candidates.tsv"
for i in 10984 10985; do
    pre="$out/residual"
    m=$(awk -v j="$i" '$1==j{print $4}' "$pre/active.tsv")
    o="$pre/$i-old.tsv"; n="$pre/$i-new.tsv"
    p="$pre/$i"; mkdir "$p"
    args=("$m" "$o" "$(count "$o")" "$n" "$(count "$n")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    "$out/literal" "$obs" "${args[@]}" >"$p/literal.tsv" 2>"$p/literal.log"
done
mkdir "$out/fresh"
"$out/original" "$U" "$(count "$U")" "$g" "$total" "$out/fresh" execute 22162 99728 22163 99729 >"$out/fresh/active.tsv"
J="$out/fresh/22163-all.tsv"
"$out/menu" "$J" "$(count "$J")" "$g" "$total" >"$out/J-candidates.tsv"
for i in 22162 22163; do
    pre="$out/fresh"
    m=$(awk -v j="$i" '$1==j{print $4}' "$pre/active.tsv")
    o="$pre/$i-old.tsv"; n="$pre/$i-new.tsv"
    p="$pre/$i"; mkdir "$p"
    args=("$m" "$o" "$(count "$o")" "$n" "$(count "$n")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
done

# Measure nested controls on both histories. Keep them separate from
# the actual proof stages where other corrections may already apply.
mkdir "$out/probe"
"$out/original" "$U" "$(count "$U")" "$g" "$total" "$out/probe" probe 11602 58995 17252 71701 >"$out/probe/active.tsv"
for i in 11602 17252; do
    pre="$out/probe"
    m=$(awk -v j="$i" '$1==j{print $4}' "$pre/active.tsv")
    o="$pre/$i-old.tsv"; n="$pre/$i-new.tsv"
    p="$pre/$i"; mkdir "$p"
    args=("$m" "$o" "$(count "$o")" "$n" "$(count "$n")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    "$out/local" "$obs" "${args[@]}" >"$p/local.tsv" 2>"$p/local.log"
done
mkdir "$out/probe-extra"
"$out/original" "$J" "$(count "$J")" "$g" "$total" "$out/probe-extra" probe 11604 58997 17253 71701 >"$out/probe-extra/active.tsv"
for i in 11604 17253; do
    pre="$out/probe-extra"
    m=$(awk -v j="$i" '$1==j{print $4}' "$pre/active.tsv")
    o="$pre/$i-old.tsv"; n="$pre/$i-new.tsv"
    p="$pre/$i"; mkdir "$p"
    args=("$m" "$o" "$(count "$o")" "$n" "$(count "$n")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    "$out/local" "$obs" "${args[@]}" >"$p/local.tsv" 2>"$p/local.log"
done

# Recount all disjoint intervention costs and install the chosen order.
"$out/cost" "$J" "$(count "$J")" "$g" "$total" "$out/J-candidates.tsv" 1484 4301 6855 32389 24492 325916 >"$out/J-costs.tsv"
"$out/cost" "$V" "$(count "$V")" "$g" "$total" "$out/V-candidates.tsv" 1437 4301 5737 32389 18444 325916 >"$out/V-costs.tsv"
mkdir "$out/plan"
items=(11602 58995 11604 58997 17252 71701 17253 71701 1484 4301 6855 32389 24492 325916)
"$out/chain" "$J" "$(count "$J")" "$g" "$total" "$out/plan" plan "${items[@]}" >"$out/edges.tsv"
python3 -B "$here/b29_distance_order.py" "$out/edges.tsv" >"$out/order.txt"
ordered=()
reverse=()
while read -r i image; do
    ordered+=("$i" "$image")
    reverse=("$i" "$image" "${reverse[@]}")
done <"$out/order.txt"
"$out/chain" "$J" "$(count "$J")" "$g" "$total" "$out/plan" execute "${ordered[@]}" >"$out/plan/active.tsv"
"$out/chain" "$J" "$(count "$J")" "$g" "$total" "$out/plan" final "${reverse[@]}" >"$out/plan/reverse.count"
cmp "$out/plan/reverse.tsv" "$out/plan/${ordered[-2]}-all.tsv"
for i in 22162 22163; do
    pre="$out/fresh"; p="$pre/$i"
    m=$(awk -v j="$i" '$1==j{print $4}' "$pre/active.tsv")
    o="$pre/$i-old.tsv"; n="$pre/$i-new.tsv"
    args=("$m" "$o" "$(count "$o")" "$n" "$(count "$n")")
    "$out/literal" "$obs" "${args[@]}" >"$p/literal.tsv" 2>"$p/literal.log"
done
pre="$out/plan"
while read -r i image; do
    p="$pre/$i"; mkdir "$p"
    m=$(awk -v j="$i" '$1==j{print $4}' "$pre/active.tsv")
    o="$pre/$i-old.tsv"; n="$pre/$i-new.tsv"
    args=("$m" "$o" "$(count "$o")" "$n" "$(count "$n")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$p/gate.tsv" 2>"$p/gate.log"
    "$out/donors" "$obs" "${args[@]}" >"$p/donors.tsv" 2>"$p/donors.log"
    case "$image" in
      58995|58997|71701)
        "$out/literal" "$obs" "${args[@]}" >"$p/literal.tsv" 2>"$p/literal.log"
        ;;
      *)
        "$out/frontier" "$obs" "$m" "$o" "$(count "$o")" "$p" >"$p/frontier.tsv" 2>"$p/frontier.log"
        "$out/optional" "$obs" "${args[@]}" "$p" >"$p/optional.tsv" 2>"$p/optional.log"
        ;;
    esac
done <"$out/order.txt"

# Further unpriced round after closing the 47- and 22-tip spans.
K="$out/plan/17253-all.tsv"
"$out/menu" "$K" "$(count "$K")" "$g" "$total" >"$out/K-candidates.tsv"
"$out/cost" "$K" "$(count "$K")" "$g" "$total" "$out/K-candidates.tsv" 1530 4301 7458 32389 26220 325916 >"$out/K-costs.tsv"
build b31_distance_next next-build
mkdir "$out/next"
D="$out/plan/24492-all.tsv"
"$out/next-build" "$K" "$(count "$K")" "$g" "$total" "$D" "$(count "$D")" "$out/next" >"$out/next/active.tsv"
for i in 18939 25818; do
    m=$(awk -v j="$i" '$1==j{print $4}' "$out/next/active.tsv")
    o="$out/next/$i-old.tsv"; n="$out/next/$i-new.tsv"
    "$out/gate" "$obs" "$i" "$m" "$o" "$(count "$o")" "$n" "$(count "$n")" \
        >"$out/next/$i-gate.tsv" 2>"$out/next/$i-gate.log"
done

# Isolate the last two 36-tip changes with B29 interiors. At 20 tips
# compare the incremental ledger with a full frontier from scratch.
mkdir "$out/isolated"
"$out/original" "$U" "$(count "$U")" "$old" "$old_total" "$out/isolated" execute 1484 4301 6855 32389 24492 325771 >"$out/isolated/active.tsv"
mkdir "$out/isolated/direct"
p="$out/isolated/direct"
m=$(awk '$1==1484{print $4}' "$out/isolated/active.tsv")
o="$out/isolated/1484-old.tsv"
n="$out/isolated/1484-new.tsv"
"$out/frontier" "$obs" "$m" "$o" "$(count "$o")" "$p" >"$p/frontier.tsv" 2>"$p/frontier.log"
"$out/optional" "$obs" "$m" "$o" "$(count "$o")" "$n" "$(count "$n")" "$p" >"$p/optional.tsv" 2>"$p/optional.log"
mark=$(awk '$1==10984{print $4}' "$out/residual/active.tsv")
while read -r i x; do
    pre="$out/isolated"
    m=$(awk -v j="$i" '$1==j{print $4}' "$pre/active.tsv")
    prior="$src30/distance/plan/$x"
    args=()
    for prefix in "$prior" "$pre/$i"; do
        for side in old new; do
            f="$prefix-$side.tsv"
            args+=("$f" "$(count "$f")")
        done
    done
    if [[ $i == 1484 ]]; then args+=("$pre/direct"); fi
    "$out/delta" "$obs" "$m" "$mark" "$prior" "${args[@]}" >"$pre/$i.tsv" 2>"$pre/$i.log"
done <<'PAIRS'
1484 1437
6855 5737
24492 18444
PAIRS

# Reissue just the mixed pairs not already priced at smaller cost.
while read -r i x; do
    pre="$out/plan"
    m=$(awk -v j="$i" '$1==j{print $4}' "$pre/active.tsv")
    prior="$src30/distance/plan/$x-new.tsv"
    fresh="$pre/$i-new.tsv"
    diff_args=()
    if [[ $i == 6855 ]]; then diff_args+=("$pre/$i/differences.tsv"); fi
    "$out/reuse" "$obs" "$m" "$src30/distance/plan/$x" "$prior" "$(count "$prior")" "$pre/$i" "$fresh" "$(count "$fresh")" \
        "${diff_args[@]}" >"$pre/$i/reuse.tsv" 2>"$pre/$i/reuse.log"
done <<'PAIRS'
1484 1437
6855 5737
24492 18444
PAIRS

# Verify the named populations and the alternatives in both vintages.
"$out/cost" "$U" "$(count "$U")" "$old" "$old_total" "$out/U-legacy.tsv" 1484 4301 6855 32389 24492 325771 >"$out/U-costs.tsv"
mkdir "$out/panels"
"$out/panels-build" "$out/panels" "$V" "$(count "$V")" "$U" "$(count "$U")" "$J" "$(count "$J")" "$old" "$old_total" "$g" "$total" >"$out/panels.tsv"
cmp "$out/isolated/24492-all.tsv" "$out/panels/restored.tsv"
args=()
append() { args+=("$1" "$(count "$1")"); }
for f in "$old" "$g" "$T" "$M" "$C" "$out/panels/fixed.tsv"; do append "$f"; done
for pre in "$out/residual" "$out/fresh" "$out/plan"; do
    while read -r i; do
        args+=("$(awk -v j="$i" '$1==j{print $4}' "$pre/active.tsv")")
        for side in old new all; do append "$pre/$i-$side.tsv"; done
    done < <(tail -n +2 "$pre/active.tsv" | cut -f1)
done
for f in "$src24/distance/1000-10.tsv" "$src24/distance/2000-14.tsv" "$src27/distance/panel-34.tsv" \
         "$R" "$X" "$W" "$Z" "$P" "$N" "$M" "$C" "$V" "$T" "$U" "$J" "$out/plan/reverse.tsv"; do append "$f"; done
for label in restored old_single old_nested fixed_single same_prefix fixed reanchored nested_single; do
    append "$out/panels/$label.tsv"
done
"$out/overlap" "$out/marked.tsv" "$out/history.tsv" "$out/parents.tsv" "$out/aliases.tsv" "${args[@]}" >"$out/overlap.tsv"
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$here/b27_distance_control.py" "$out/control" "$out/sankoff.tsv" 2>"$out/control.log"
reject() {
    local tool=$1 base=$2 name=$3 expected=$4
    shift 4
    if "$tool" "$base" "$(count "$base")" "$g" "$total" "$out/plan" plan "$@" >/dev/null 2>"$out/$name.log"; then
        echo "accepted damaged substitution $name" >&2
        exit 1
    fi
    grep -Fxq "$expected" "$out/$name.log"
}
reject "$out/original" "$J" alias 'B29 patch: unlicensed cut or target' 17252 71701 17253 71701
reject "$out/chain" "$J" repeated 'B31 patch: repeated old state' 17252 71701 17252 71701
reject "$out/chain" "$J" swapped 'B31 patch: partial donor' 11602 58997
reject "$out/chain" "$V" nested 'B31 patch: intersecting grafts' 10240 58990 10245 58995
"$out/product_control" "$J" "$(count "$J")" >"$out/product-control.tsv"
python3 -B "$here/b31_distance_report.py" "$out" "$root"
verify
