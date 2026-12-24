#!/usr/bin/env bash
# Replay from immutable B31 and new sibling B32 charts, or audit the deposit.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=()
if [[ ${1:-} == --check ]]; then check=(--check); shift; fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A32-B32
root=$(realpath -e "$2")
if (( ! ${#check[@]} )); then mkdir -p "$1"; fi
x=$(realpath -e "$1")
a=$root/larch3-A30-B30.H0IyfLus/enrichment
b=$root/larch3-A31-B31.hrSfmI5A/enrichment
c=$(realpath -e "$x/../enrichment")
if (( ! ${#check[@]} )); then
    [[ -z $(ls -A "$x") ]] || { echo "expected an empty reply output directory" >&2; exit 1; }
    cp "$t/b32_reply_protocol.txt" "$x/protocol.txt"
    scratch=$(mktemp -d "$x/.native.XXXXXXXX")
    trap 'rm -r -- "$scratch"' EXIT
    mkdir "$x/B31" "$x/B32" "$scratch/old" "$scratch/new"
    ln -s "$b/claims.tsv" "$b/packets.tsv" "$scratch/old/"
    ln -s "$c/claims.tsv" "$c/packets.tsv" "$scratch/new/"
    g++ -O2 -march=native -std=c++20 "$t/b32_reply.cpp" -lgmpxx -lgmp -o "$scratch/run"
    archive_count() { tail -1 "$1/full/batches.tsv" | cut -f8; }
    "$scratch/run" B31 "$b/" "$(archive_count "$a")" "$(archive_count "$b")" "$scratch/old/" "$x/B31/"
    "$scratch/run" B32 "$c/" "$(archive_count "$b")" "$(archive_count "$c")" "$scratch/new/" "$x/B32/"
    "${PYTHON:-python3}" -B "$t/b32_reply_physical.py" "$x"
fi
cmp "$t/b32_reply_protocol.txt" "$x/protocol.txt"
"${PYTHON:-python3}" -B "$t/b32_reply_verify.py" "${check[@]}" "$x" "$root"
for file in build flow work menus transfer methods sources obstruction status purchases physical shape degree conflict witness; do
    cmp "$x/reply-$file.tsv" "$tables/b32-reply-$file.tsv"
done
