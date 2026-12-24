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
obs="$src19/enrichment/obs.txt"
old="$src27/enrichment/full/restricted.tsv"
grammar="$src28/enrichment/full/restricted.tsv"
total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A28-B28/b28-enrich-result.tsv")
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$src19" && sha256sum --quiet --check)
for stage in 27 28; do
    source_dir="src$stage"
    awk -F'\t' '$1=="full/restricted.tsv"{print $2 "  " $1}' "$pub/A$stage-B$stage/b$stage-enrich-pins.tsv" |
        (cd "${!source_dir}/enrichment" && sha256sum --quiet --check)
done
for stage in 24 27 28; do
    source_dir="src$stage"
    (cd "${!source_dir}" && sha256sum --quiet --check "$pub/A$stage-B$stage/d10-distance-pins.sha256")
done
if [[ $mode == run ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
verify() {
    local pins="$pub/A29-B29/d10-distance-pins.sha256"
    cmp "$pins" "$out/d10-distance-pins.sha256"
    sed 's@  distance/@  @' "$pins" | (cd "$out" && sha256sum --quiet --check)
    python3 -B "$here/b29_distance_report.py" "$out" "$root" --check
}
if [[ $mode == check ]]; then verify; exit 0; fi
command -v zstd >/dev/null
build() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$out/$2"
}
build b22_distance_adjacent adjacent
build b27_distance_control control
"$out/adjacent" >"$out/ports.tsv"
python3 -B "$here/b27_distance_control.py" "$out/control" "$out/sankoff.tsv" 2>"$out/control.log"

# Same exact expansion, branch moments and grouped adjacent pass, now
# on the entire enlarged B28 grammar. Remove the raw cache on exit.
B28_SERIAL=${B29_SERIAL:-0} bash "$here/b28_distance_two.sh" "$out" "$obs" "$grammar" "$total" >"$out/two.log" 2>&1
for tool in gate frontier optional; do build "b27_distance_$tool" "$tool"; done
for tool in screen donors local; do build "b28_distance_$tool" "$tool"; done
for tool in menu chain cost literal overlap product_control; do build "b29_distance_$tool" "$tool"; done

count() { tail -n1 "$1" | cut -f3; }
mask() { awk -v i="$1" '$1==i{print $4}' "$2"; }
menu() { "$out/menu" "$1" "$(count "$1")" "$grammar" "$total" >"$2"; }
chain() {
    local base=$1 dir=$2 action=$3
    shift 3
    "$out/chain" "$base" "$(count "$base")" "$grammar" "$total" "$dir" "$action" "$@"
}
R="$src27/distance/16995-old.tsv"
X="$src28/distance/graft/47256-new.tsv"
W="$src28/distance/double/9387-new.tsv"
Z="$src28/distance/double/1436-new.tsv"
P="$src28/distance/triple/9899-new.tsv"
prior_mask=$(awk '$1=="graft"{print $3}' "$pub/A28-B28/d10-distance-proposals.tsv")
for v in R X P; do
    f=${!v}
    menu "$f" "$out/$v-candidates.tsv"
    "$out/screen" "$obs" "$f" "$(count "$f")" "$prior_mask" "$out/$v-candidates.tsv" 297 \
        >"$out/$v-screen.tsv" 2>"$out/$v-screen.log"
done
anchors=(1436 4301 5678 32389 15206 325494)
"$out/cost" "$R" "$(count "$R")" "$grammar" "$total" "$out/R-candidates.tsv" "${anchors[@]}" >"$out/costs.tsv"

# Isolate every state at the selected span, even though the other states
# on this same span cannot occur in its accepting contexts.
trio=(12840 99262 12841 99263 12842 99264)
probe="$out/probe"
mkdir "$probe"
chain "$R" "$probe" probe "${trio[@]}" >"$probe/active.tsv"
literal() {
    local dir=$1 i=$2 m=$3
    local a="$dir/$i-old.tsv" b="$dir/$i-new.tsv" path="$dir/$i"
    local -a inputs=("$obs" "$m" "$a" "$(count "$a")" "$b" "$(count "$b")")
    mkdir "$path"
    "$out/donors" "${inputs[@]}" >"$path/donors.tsv" 2>"$path/donors.log"
    "$out/literal" "${inputs[@]}" >"$path/literal.tsv" 2>"$path/literal.log"
}
for i in 12840 12841 12842; do literal "$probe" "$i" "$(mask "$i" "$out/R-candidates.tsv")"; done

first="$out/first"
second="$out/second"
mkdir "$first" "$second"
chain "$R" "$first" execute "${trio[@]}" >"$first/active.tsv"
for i in 12840 12841 12842; do
    for side in old new; do cmp "$probe/$i-$side.tsv" "$first/$i-$side.tsv"; done
done
# Restrict the nested 21-tip intervention to the remaining original
# state, outside all three expanded interiors. The other five stems
# are disjoint from this cut and from each other.
wide="$first/12842-all.tsv"
menu "$wide" "$out/wide-candidates.tsv"
items=()
for image in 62470 24189 112577 4301 32389 325494; do
    i=$(awk -v j="$image" '$2==j{print $1}' "$out/wide-candidates.tsv")
    [[ $i =~ ^[0-9]+$ ]]
    items+=("$i" "$image")
done
chain "$wide" "$second" plan "${items[@]}" >"$out/edges.tsv"
python3 -B "$here/b29_distance_order.py" "$out/edges.tsv" >"$out/order.txt"
ordered=()
reverse=()
while read -r i image; do
    ordered+=("$i" "$image")
    reverse=("$i" "$image" "${reverse[@]}")
done <"$out/order.txt"
chain "$wide" "$second" execute "${ordered[@]}" >"$second/active.tsv"
chain "$wide" "$second" final "${reverse[@]}" >"$second/reverse.count"
cmp "$second/reverse.tsv" "$second/${ordered[-2]}-all.tsv"
optional() {
    local dir=$1 i=$2 m=$3 image=$4
    local a="$dir/$i-old.tsv" b="$dir/$i-new.tsv" path="$dir/$i"
    local -a inputs=("$obs" "$m" "$a" "$(count "$a")" "$b" "$(count "$b")")
    mkdir "$path"
    "$out/gate" "$obs" "$i" "${inputs[@]:1}" >"$path/gate.tsv" 2>"$path/gate.log"
    "$out/donors" "${inputs[@]}" >"$path/donors.tsv" 2>"$path/donors.log"
    if [[ $image == 112577 || $image == 24189 ]]; then
        # The full signed forest comparison discharges these two steps
        # without ever constructing a two-edit exterior.
        "$out/local" "${inputs[@]}" >"$path/local.tsv" 2>"$path/local.log"
        awk 'NR>1 && ($6 || $7){exit 1}' "$path/local.tsv"
        return
    fi
    "$out/frontier" "$obs" "$m" "$a" "$(count "$a")" "$path" >"$path/frontier.tsv" 2>"$path/frontier.log"
    "$out/optional" "${inputs[@]}" "$path" >"$path/optional.tsv" 2>"$path/optional.log"
}
while read -r i image; do
    cut=$(mask "$i" "$out/wide-candidates.tsv")
    if [[ $image == 62470 ]]; then
        literal "$second" "$i" "$cut"
    else
        optional "$second" "$i" "$cut" "$image"
    fi
done <"$out/order.txt"

args=()
for f in "$old" "$grammar" "$src24/distance/1000-10.tsv" "$src24/distance/2000-14.tsv" \
         "$src27/distance/panel-34.tsv" "$R" "$X" "$W" "$Z" "$P" "$second/reverse.tsv"; do
    args+=("$f" "$(count "$f")")
done
for dir in "$first" "$second"; do
    while read -r i; do
        for side in old new all; do
            f="$dir/$i-$side.tsv"
            args+=("$f" "$(count "$f")")
        done
    done < <(tail -n+2 "$dir/active.tsv" | cut -f1)
done
"$out/overlap" "$out/marked.tsv" "$out/history.tsv" "${args[@]}" >"$out/overlap.tsv"
# On the real data the same named span can license different contexts.
# Reject both a wrong image at equal span and a stale nested proposal.
reject() {
    local name=$1 expected=$2
    shift 2
    if chain "$R" "$probe" plan "$@" >/dev/null 2>"$out/$name.log"; then
        echo "accepted damaged substitution $name" >&2
        exit 1
    fi
    grep -Fxq "B29 patch: $expected" "$out/$name.log"
}
reject swapped 'partial donor' 12840 99263
reject nested 'intersecting grafts' 12840 99262 11665 62470
"$out/product_control" "$wide" "$(count "$wide")" >"$out/product-control.tsv"
python3 -B "$here/b29_distance_report.py" "$out" "$root"
verify
