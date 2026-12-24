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
obs="$src19/enrichment/obs.txt"
old="$src28/enrichment/full/restricted.tsv"
grammar="$src29/enrichment/full/restricted.tsv"
total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A29-B29/b29-enrich-result.tsv")
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$src19" && sha256sum --quiet --check)
for stage in 28 29; do
    source_dir="src$stage"
    awk -F'\t' '$1=="full/restricted.tsv"{print $2 "  " $1}' "$pub/A$stage-B$stage/b$stage-enrich-pins.tsv" |
        (cd "${!source_dir}/enrichment" && sha256sum --quiet --check)
done
for stage in 24 27 28 29; do
    source_dir="src$stage"
    (cd "${!source_dir}" && sha256sum --quiet --check "$pub/A$stage-B$stage/d10-distance-pins.sha256")
done
if [[ $mode == run ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
verify() {
    local pins="$pub/A30-B30/d10-distance-pins.sha256"
    cmp "$pins" "$out/d10-distance-pins.sha256"
    sed 's@  distance/@  @' "$pins" | (cd "$out" && sha256sum --quiet --check)
    python3 -B "$here/b30_distance_report.py" "$out" "$root" --check
}
if [[ $mode == check ]]; then verify; exit 0; fi
command -v zstd >/dev/null
build() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
# Rebuild the full Fitch grammar. Keep the two readers sequential to
# bound memory while streaming the temporary cache.
B28_SERIAL=1 bash "$here/b28_distance_two.sh" "$out" "$obs" "$grammar" "$total" >"$out/two.log" 2>&1
build b22_distance_adjacent adjacent
for tool in control gate frontier optional; do build "b27_distance_$tool" "$tool"; done
build b28_distance_donors donors
build b28_distance_local local
for tool in menu chain cost literal product_control; do build "b29_distance_$tool" "$tool"; done
build b30_distance_overlap overlap
build b30_distance_ceiling ceiling

count() { tail -n1 "$1" | cut -f3; }
R="$src27/distance/16995-old.tsv"
X="$src28/distance/graft/47256-new.tsv"
W="$src28/distance/double/9387-new.tsv"
Z="$src28/distance/double/1436-new.tsv"
P="$src28/distance/triple/9899-new.tsv"
Y="$src29/distance/first/12842-all.tsv"
V="$src29/distance/second/13233-all.tsv"
pre70="$src29/distance/second/5679-all.tsv"
N="$src29/distance/second/17337-all.tsv"

# Compare disjoint offers before and after the inherited 20/33/70 changes.
for v in R Y V pre70 N; do
    f=${!v}
    "$out/menu" "$f" "$(count "$f")" "$grammar" "$total" >"$out/$v-candidates.tsv"
done
for tag in R Y V pre70 N; do
    f=${!tag}
    candidates="$out/$tag-candidates.tsv"
    anchor=()
    for target in 4301 32389 325771; do
        i=$(awk -v j="$target" '$2==j{print $1}' "$candidates")
        [[ $i =~ ^[0-9]+$ ]]
        anchor+=("$i" "$target")
    done
    if [[ $tag != V ]]; then
        awk 'NR==1 || $2==58990 || $2==59112 || $2==99595 || $2==99596' "$candidates" >"$out/$tag-selected.tsv"
        candidates="$out/$tag-selected.tsv"
    fi
    "$out/cost" "$f" "$(count "$f")" "$grammar" "$total" "$candidates" "${anchor[@]}" >"$out/$tag-costs.tsv"
done

# Optimize all orders of the seven changes on V, then reopen the older
# N history independently. All three builds must be identical.
sel=(10240 58990 10330 59112 16114 99595 16115 99596 1437 4301 5737 32389 18444 325771)
pre="$out/plan"
mkdir "$pre"
"$out/chain" "$V" "$(count "$V")" "$grammar" "$total" "$pre" plan "${sel[@]}" >"$out/edges.tsv"
python3 -B "$here/b29_distance_order.py" "$out/edges.tsv" >"$out/order.txt"
ordered=()
reverse=()
while read -r i image; do
    ordered+=("$i" "$image")
    reverse=("$i" "$image" "${reverse[@]}")
done <"$out/order.txt"
"$out/chain" "$V" "$(count "$V")" "$grammar" "$total" "$pre" execute "${ordered[@]}" >"$pre/active.tsv"
"$out/chain" "$V" "$(count "$V")" "$grammar" "$total" "$pre" final "${reverse[@]}" >"$pre/reverse.count"
cmp "$pre/reverse.tsv" "$pre/${ordered[-2]}-all.tsv"
prior=()
while read -r _ image; do
    i=$(awk -v j="$image" '$2==j{print $1}' "$out/N-candidates.tsv")
    [[ $i =~ ^[0-9]+$ ]]
    prior+=("$i" "$image")
done <"$out/order.txt"
mkdir "$out/history"
"$out/chain" "$N" "$(count "$N")" "$grammar" "$total" "$out/history" final "${prior[@]}" >"$out/history/reverse.count"
cmp "$out/history/reverse.tsv" "$out/plan/18444-all.tsv"

# The four new states require the explicit failed-floor path. The
# inherited states can use the stronger mixed floor after the gate.
while read -r i image; do
  dir="$pre/$i"
  mkdir "$dir"
  o="$pre/$i-old.tsv"
  n="$pre/$i-new.tsv"
  m=$(awk -v j="$i" '$1==j{print $4}' "$pre/active.tsv")
  args=("$m" "$o" "$(count "$o")" "$n" "$(count "$n")")
  "$out/gate" "$obs" "$i" "${args[@]}" >"$dir/gate.tsv" 2>"$dir/gate.log"
  "$out/donors" "$obs" "${args[@]}" >"$dir/donors.tsv" 2>"$dir/donors.log"
  case $image in
    59112|58990|99595|99596)
        "$out/literal" "$obs" "${args[@]}" >"$dir/literal.tsv" 2>"$dir/literal.log"
        if [[ $image == 99596 ]]; then
            "$out/local" "$obs" "${args[@]}" >"$dir/local.tsv" 2>"$dir/local.log"
        fi
        ;;
    *)
        "$out/frontier" "$obs" "$m" "$o" "$(count "$o")" "$dir" >"$dir/frontier.tsv" 2>"$dir/frontier.log"
        "$out/optional" "$obs" "${args[@]}" "$dir" >"$dir/optional.tsv" 2>"$dir/optional.log"
        ;;
  esac
done <"$out/order.txt"

args=()
for f in "$old" "$grammar" "$V" "$N" "$src24/distance/1000-10.tsv" "$src24/distance/2000-14.tsv" \
         "$src27/distance/panel-34.tsv" "$R" "$X" "$W" "$Z" "$P" "$out/plan/reverse.tsv" "$out/history/reverse.tsv"; do
    args+=("$f" "$(count "$f")")
done
while read -r i _; do
    args+=("$(awk -v j="$i" '$1==j{print $4}' "$out/plan/active.tsv")")
    for side in old new all; do
        f="$out/plan/$i-$side.tsv"
        args+=("$f" "$(count "$f")")
    done
done <"$out/order.txt"
"$out/overlap" "$out/marked.tsv" "$out/history.tsv" "$out/parents.tsv" "${args[@]}" >"$out/overlap.tsv"
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$here/b27_distance_control.py" "$out/control" "$out/sankoff.tsv" 2>"$out/control.log"
reject() {
    local name=$1 expected=$2
    shift 2
    if "$out/chain" "$V" "$(count "$V")" "$grammar" "$total" "$out/plan" plan "$@" >/dev/null 2>"$out/$name.log"; then
        echo "accepted damaged substitution $name" >&2
        exit 1
    fi
    grep -Fxq "B29 patch: $expected" "$out/$name.log"
}
reject swapped 'partial donor' 16114 99596
reject nested 'intersecting grafts' 16114 99595 16078 99528
"$out/product_control" "$V" "$(count "$V")" >"$out/product-control.tsv"
# Count the unrestricted bundles on the same three spans separately.
# These last two 36-tip states receive no three-move certification.
diag="$out/residual"
mkdir "$diag"
"$out/chain" "$V" "$(count "$V")" "$grammar" "$total" "$diag" probe 10241 58991 10242 58992 >"$diag/active.tsv"
for i in 10241 10242; do
    m=$(awk -v j="$i" '$1==j{print $4}' "$diag/active.tsv")
    o="$diag/$i-old.tsv"
    n="$diag/$i-new.tsv"
    args=("$m" "$o" "$(count "$o")" "$n" "$(count "$n")")
    "$out/gate" "$obs" "$i" "${args[@]}" >"$diag/$i-gate.tsv" 2>"$diag/$i-gate.log"
    "$out/local" "$obs" "${args[@]}" >"$diag/$i-local.tsv" 2>"$diag/$i-local.log"
done
current="$out/plan/18444-all.tsv"
"$out/ceiling" "$V" "$(count "$V")" "$grammar" "$total" "$current" "$(count "$current")" "$out/residual" >"$out/ceiling.tsv"
python3 -B "$here/b30_distance_report.py" "$out" "$root"
verify
