#!/usr/bin/env bash
# Reprice B33 using the previous release of the chart as the projection check.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=()
if [[ ${1:-} == --check ]]; then check=(--check); shift; fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A33-B33
root=$(realpath -e "$2")
if (( ! ${#check[@]} )); then mkdir -p "$1"; fi
x=$(realpath -e "$1")
b=$root/larch3-A32-B32.KvjqtxmH/enrichment
c=$(realpath -e "$x/../enrichment")
if (( ! ${#check[@]} )); then
    [[ -z $(ls -A "$x") ]] || { echo "expected an empty reply output directory" >&2; exit 1; }
    cp "$t/b33_reply_protocol.txt" "$x/protocol.txt"
    cp "$tables/b33-reply-lock.sha256" "$x/lock.sha256"
fi
cmp "$t/b33_reply_protocol.txt" "$x/protocol.txt"
cmp "$tables/b33-reply-lock.sha256" "$x/lock.sha256"
(cd "$x" && sha256sum -c lock.sha256)
if (( ! ${#check[@]} )); then
    scratch=$(mktemp -d "$x/.native.XXXXXXXX")
    trap 'rm -r -- "$scratch"' EXIT
    mkdir "$x/B33"
    ln -s "$c/claims.tsv" "$c/packets.tsv" "$scratch/"
    g++ -O2 -march=native -std=c++20 "$t/b33_reply.cpp" -lgmpxx -lgmp -o "$scratch/run"
    archive_count() { tail -1 "$1/full/batches.tsv" | cut -f8; }
    "$scratch/run" --fixture "$x/B33/"
    "$scratch/run" "$c/" "$(archive_count "$b")" "$(archive_count "$c")" "$scratch/" "$x/B33/" |
        gzip -n -1 > "$x/B33/vectors.tsv.gz"
    "${PYTHON:-python3}" -B "$t/b33_reply_physical.py" "$x"
fi
"${PYTHON:-python3}" -B "$t/b33_reply_verify.py" "${check[@]}" "$x" "$root"
for file in build flow work menus transfer methods routes controls summary sources obstruction status purchases physical shape degree conflict witness; do
    cmp "$x/reply-$file.tsv" "$tables/b33-reply-$file.tsv"
done
