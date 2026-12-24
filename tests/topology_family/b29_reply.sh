#!/usr/bin/env bash
# Run after B29 enrichment. --check is read-only and uses the sealed deposit.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=()
if [[ ${1:-} == --check ]]; then check=(--check); shift; fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A29-B29
root=$(realpath -e "$2")
if (( ! ${#check[@]} )); then mkdir -p "$1"; fi
x=$(realpath -e "$1")
a=$root/larch3-A27-B27.vrbzyRru/enrichment
b=$root/larch3-A28-B28.6yV6R34x/enrichment
c=$(realpath -e "$x/../enrichment")
if (( ! ${#check[@]} )); then
    [[ -z $(ls -A "$x") ]] || { echo "expected an empty reply output directory" >&2; exit 1; }
    scratch=$(mktemp -d "$x/.native.XXXXXXXX")
    trap 'rm -rf -- "$scratch"' EXIT
    mkdir "$x/B28" "$x/B29" "$scratch/old" "$scratch/new"
    ln -s "$b/claims.tsv" "$b/packets.tsv" "$scratch/old/"
    ln -s "$c/claims.tsv" "$c/packets.tsv" "$scratch/new/"
    cp "$t/b29_reply_protocol.txt" "$x/protocol.txt"
    cp "$t/b29_reply_local.txt" "$x/local.txt"
    archive_count() { tail -1 "$1/full/batches.tsv" | cut -f8; }
    compare_charts() {
        "$scratch/run" B28 "$a/" "$b/" "$(archive_count "$a")" "$(archive_count "$b")" \
            "$scratch/old/" "$x/B28/" "$@"
        "$scratch/run" B29 "$b/" "$c/" "$(archive_count "$b")" "$(archive_count "$c")" \
            "$scratch/new/" "$x/B29/" "$@"
    }
    for source in b29_reply b29_reply_local; do
        g++ -O2 -march=native -std=c++20 "$t/$source.cpp" -lgmpxx -lgmp -o "$scratch/run"
        compare_charts
    done
    compare_charts --buffered
fi
cmp "$t/b29_reply_protocol.txt" "$x/protocol.txt"
cmp "$t/b29_reply_local.txt" "$x/local.txt"
"${PYTHON:-python3}" -B "$t/b29_reply_verify.py" "${check[@]}" "$x" "$root"
for name in build flow work prices menus transfer decisions examples sources; do
    cmp "$x/reply-$name.tsv" "$tables/b29-reply-$name.tsv"
done
