#!/usr/bin/env bash
# Replay the complete B28 neighborhood certificate, or validate its
# deterministic receipts and physical donors without changing the archive.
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
src26="$root/larch3-A26-B26.aSa3Lwr5"
src27="$root/larch3-A27-B27.vrbzyRru"
obs="$src19/enrichment/obs.txt"
old="$src26/enrichment/full/restricted.tsv"
grammar="$src27/enrichment/full/restricted.tsv"
prior="$src27/distance"
total=$(awk -F'\t' '$1=="direct"{print $6}' "$pub/A27-B27/b27-enrich-result.tsv")
grep -E '  enrichment/obs.txt$' "$pub/A19-B19/d10-enrich.sha256" | (cd "$src19" && sha256sum --quiet --check)
for stage in 26 27; do
    source_dir="src$stage"
    awk -F'\t' '$1=="full/restricted.tsv"{print $2 "  " $1}' "$pub/A$stage-B$stage/b$stage-enrich-pins.tsv" |
        (cd "${!source_dir}/enrichment" && sha256sum --quiet --check)
done
(cd "$src24" && sha256sum --quiet --check "$pub/A24-B24/d10-distance-pins.sha256")
(cd "$src27" && sha256sum --quiet --check "$pub/A27-B27/d10-distance-pins.sha256")
if [[ $mode == run ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
verify() {
    local pins="$pub/A28-B28/d10-distance-pins.sha256"
    cmp "$pins" "$out/d10-distance-pins.sha256"
    sed 's@  distance/@  @' "$pins" | (cd "$out" && sha256sum --quiet --check)
    python3 -B "$here/b28_distance_report.py" "$out" "$root" --check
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

# The raw proof and the cut proof are independent. Run them in order to limit
# peak resident memory. The raw snapshot is removed before constructing cuts.
bash "$here/b28_distance_two.sh" "$out" "$obs" "$grammar" "$total" >"$out/two.log" 2>&1
for tool in menu splice gate frontier optional; do build "b27_distance_$tool" "$tool"; done
for tool in screen donors overlap local joint; do build "b28_distance_$tool" "$tool"; done

count() { tail -n1 "$1" | cut -f3; }
mask() { awk -v i="$1" '$1==i{print $4}' "$2"; }
menu() { "$out/menu" "$1" "$(count "$1")" "$grammar" "$total" >"$2"; }
splice() {
    local base=$1 dir=$2 table=$3
    shift 3
    local i m a b
    local -a arguments=()
    "$out/splice" "$base" "$(count "$base")" "$grammar" "$total" "$dir" "$@" >"$dir/active.tsv"
    while (( $# )); do
        i=$1
        m=$(mask "$i" "$table")
        a="$dir/$i-old.tsv"
        b="$dir/$i-new.tsv"
        arguments+=("$i" "$m" "$a" "$(count "$a")" "$b" "$(count "$b")")
        shift 2
    done
    "$out/gate" "$obs" "${arguments[@]}" >"$dir/gates.tsv" 2>"$dir/gates.log"
}
prove() {
    local dir=$1 m=$2 a=$3 b=$4
    local -a stems=("$obs" "$m" "$a" "$(count "$a")" "$b" "$(count "$b")")
    "$out/donors" "${stems[@]}" >"$dir/donors.tsv" 2>"$dir/donors.log"
    if [[ $dir == "$out/graft" ]]; then
        cp "$prior"/{profiles,exterior,frontier}.tsv "$dir/"
    else
        "$out/frontier" "$obs" "$m" "$a" "$(count "$a")" "$dir" >"$dir/frontier.tsv" 2>"$dir/frontier.log"
    fi
    "$out/optional" "${stems[@]}" "$dir" >"$dir/optional.tsv" 2>"$dir/optional.log"
}
mkdir "$out"/{graft,disjoint,bridge,double,first20,last20,both,triple,reverse}
G="$prior/16995-new.tsv"
R="$prior/16995-old.tsv"
X="$out/graft/47256-new.tsv"
J="$out/bridge/5678-new.tsv"
W="$out/double/9387-new.tsv"
K="$out/bridge/1436-new.tsv"
Z="$out/double/1436-new.tsv"
S="$out/double/9387-old.tsv"
T="$out/double/1436-old.tsv"
M="$out/both/6190-old.tsv"
L="$out/both/6190-new.tsv"
Q="$out/triple/9899-old.tsv"
P="$out/triple/9899-new.tsv"

# The state IDs below are tied to the pinned B27 order. The report
# reselects the winning cuts from every eligible candidate and checks
# the matching states across the two orders by mask and target ID.
menu "$G" "$out/16995-new-candidates.tsv"
x=$(mask 47256 "$out/16995-new-candidates.tsv")
splice "$G" "$out/graft" "$out/16995-new-candidates.tsv" 47256 325162
cmp "$G" "$out/graft/47256-old.tsv"
prove "$out/graft" "$x" "$G" "$X"
table="$out/disjoint/candidates.tsv"
menu "$X" "$table"
"$out/screen" "$obs" "$X" "$(count "$X")" "$x" "$table" 73 >"$out/disjoint/screen.tsv" 2>"$out/disjoint/screen.log"
splice "$X" "$out/disjoint" "$table" 9397 32399 21322 106629 21617 111334 21582 111261
splice "$X" "$out/double" "$table" 9387 32389 1436 4301
y=$(mask 9387 "$table")
menu "$R" "$out/bridge/candidates.tsv"
splice "$R" "$out/bridge" "$out/bridge/candidates.tsv" 5678 32389 1436 4301

# Reverse the proof order. Expand Y in the smaller R first. Its
# exterior avoids the enlarged X chart. Then expand X in that result.
prove "$out/bridge" "$y" "$out/bridge/5678-old.tsv" "$J"
"$out/gate" "$obs" 47256 "$x" "$J" "$(count "$J")" "$W" "$(count "$W")" \
    >"$out/double/reordered.tsv" 2>"$out/double/reordered.log"
prove "$out/double" "$x" "$J" "$W"

# The disjoint 20-tip proposal needs a fresh proof too. Compare its
# actual local signatures first to measure what a direct transfer misses.
z=$(mask 1436 "$out/bridge/candidates.tsv")
"$out/local" "$obs" "$z" "$out/double/1436-old.tsv" "$(count "$out/double/1436-old.tsv")" \
    "$Z" "$(count "$Z")" >"$out/local.tsv" 2>"$out/local.log"
prove "$out/first20" "$z" "$out/bridge/1436-old.tsv" "$K"
"$out/gate" "$obs" 47256 "$x" "$K" "$(count "$K")" "$Z" "$(count "$Z")" \
    >"$out/last20/reordered.tsv" 2>"$out/last20/reordered.log"
prove "$out/last20" "$x" "$K" "$Z"

args=()
for f in "$old" "$grammar" "$src24/distance/1000-10.tsv" "$src24/distance/2000-14.tsv" \
         "$prior/panel-34.tsv" "$R" "$G" "$X" "$out/bridge/5678-old.tsv" "$J" "$out/double/9387-old.tsv" "$W" \
         "$out/bridge/1436-old.tsv" "$K" "$out/double/1436-old.tsv" "$Z"; do
    args+=("$f" "$(count "$f")")
done
"$out/overlap" "$out/marked.tsv" "${args[@]}" >"$out/overlap.tsv"
# Combine both grants. Price in ascending interior cost order, then
# reconstruct both active slices from the other order for the union.
menu "$K" "$out/both/candidates.tsv"
menu "$Z" "$out/triple/candidates.tsv"
splice "$K" "$out/both" "$out/both/candidates.tsv" 6190 32389
splice "$Z" "$out/triple" "$out/triple/candidates.tsv" 9899 32389
prove "$out/both" "$y" "$M" "$L"
"$out/gate" "$obs" 47256 "$x" "$L" "$(count "$L")" "$P" "$(count "$P")" \
    >"$out/triple/reordered.tsv" 2>"$out/triple/reordered.log"
prove "$out/triple" "$x" "$L" "$P"
"$out/splice" "$S" "$(count "$S")" "$grammar" "$total" "$out/reverse" 1371 4301 >"$out/reverse/1371.tsv"
"$out/splice" "$W" "$(count "$W")" "$grammar" "$total" "$out/reverse" 1417 4301 >"$out/reverse/1417.tsv"
cmp "$out/reverse/1371-new.tsv" "$Q"
cmp "$out/reverse/1417-new.tsv" "$P"
args=()
for f in "$old" "$grammar" "$src24/distance/1000-10.tsv" "$src24/distance/2000-14.tsv" \
         "$prior/panel-34.tsv" "$X" "$W" "$Z" "$S" "$T" "$K" "$M" "$L" \
         "$out/reverse/1371-old.tsv" "$out/reverse/1417-old.tsv" "$Q" "$P"; do
    args+=("$f" "$(count "$f")")
done
"$out/joint" "${args[@]}" >"$out/joint.tsv"
python3 -B "$here/b28_distance_report.py" "$out" "$root"
verify
