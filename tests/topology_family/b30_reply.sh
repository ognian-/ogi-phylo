#!/usr/bin/env bash
# Run after B30 enrichment. --check validates the deposit without writing to it.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=()
if [[ ${1:-} == --check ]]; then check=(--check); shift; fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A30-B30
root=$(realpath -e "$2")
if (( ! ${#check[@]} )); then mkdir -p "$1"; fi
x=$(realpath -e "$1")
a=$root/larch3-A28-B28.6yV6R34x/enrichment
b=$root/larch3-A29-B29.mhdFDpuN/enrichment
c=$(realpath -e "$x/../enrichment")
if (( ! ${#check[@]} )); then
    [[ -z $(ls -A "$x") ]] || { echo "expected an empty reply output directory" >&2; exit 1; }
    scratch=$(mktemp -d "$x/.native.XXXXXXXX")
    trap 'rm -rf -- "$scratch"' EXIT
    mkdir "$x/B29" "$x/B30" "$scratch/old" "$scratch/new"
    ln -s "$b/claims.tsv" "$b/packets.tsv" "$scratch/old/"
    ln -s "$c/claims.tsv" "$c/packets.tsv" "$scratch/new/"
    cp "$t/b30_reply_protocol.txt" "$x/protocol.txt"
    cp "$t/b30_reply_joint.txt" "$x/joint.txt"
    g++ -O2 -march=native -std=c++20 "$t/b30_reply.cpp" -lgmpxx -lgmp -o "$scratch/run"
    archive_count() { tail -1 "$1/full/batches.tsv" | cut -f8; }
    "$scratch/run" B29 "$a/" "$b/" "$(archive_count "$a")" "$(archive_count "$b")" \
        "$scratch/old/" "$x/B29/"
    "$scratch/run" B30 "$b/" "$c/" "$(archive_count "$b")" "$(archive_count "$c")" \
        "$scratch/new/" "$x/B30/"
fi
cmp "$t/b30_reply_protocol.txt" "$x/protocol.txt"
cmp "$t/b30_reply_joint.txt" "$x/joint.txt"
"${PYTHON:-python3}" -B "$t/b30_reply_verify.py" "${check[@]}" "$x" "$root"
for name in build flow work menus transfer methods equalities prepare linear controls examples sources; do
    cmp "$x/reply-$name.tsv" "$tables/b30-reply-$name.tsv"
done
