#!/usr/bin/env bash
# Acquire both d10 panels or recompute their independent proofs and timings.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=()
if [[ ${1:-} == --check ]]; then check=(--check); shift; fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A35-B35
root=$(realpath -e "$2")
if (( ! ${#check[@]} )); then mkdir -p "$1"; fi
x=$(realpath -e "$1")
a=$root/larch3-A33-B33.E0k2xWC6/enrichment
b=$root/larch3-A34-B34.5CDG4dw9/enrichment
c=$(realpath -e "$x/../enrichment")
if (( ! ${#check[@]} )); then
    [[ -z $(ls -A "$x") ]] || { echo "expected an empty reply output directory" >&2; exit 1; }
    cp "$t/b35_reply_protocol.txt" "$x/protocol.txt"
    cp "$tables/b35-reply-lock.sha256" "$x/lock.sha256"
fi
cmp "$t/b35_reply_protocol.txt" "$x/protocol.txt"
cmp "$tables/b35-reply-lock.sha256" "$x/lock.sha256"
(cd "$x" && sha256sum -c lock.sha256)
scratch=$(mktemp -d "${TMPDIR:-/tmp}/b35-reply.XXXXXXXX")
trap 'rm -r -- "$scratch"' EXIT
if (( ! ${#check[@]} )); then
    g++ -O2 -march=native -std=c++20 "$t/b35_reply.cpp" -lgmpxx -lgmp -o "$scratch/run"
    archive_count() { tail -1 "$1/full/batches.tsv" | cut -f8; }
    run_chart() {
        mkdir "$scratch/$1" "$x/$1"
        ln -s "$3/claims.tsv" "$3/packets.tsv" "$scratch/$1/"
        "$scratch/run" "$1" "$3/" "$(archive_count "$2")" "$(archive_count "$3")" "$scratch/$1/" "$x/$1/" |
            gzip -n -1 > "$x/$1/vectors.tsv.gz"
    }
    run_chart B34 "$a" "$b"
    run_chart B35 "$b" "$c"
fi
g++ -O2 -march=native -std=c++20 "$t/b35_reply_proof.cpp" -lgmpxx -lgmp -o "$scratch/check"
"${PYTHON:-python3}" -B "$t/b35_reply_verify.py" "${check[@]}" "$x" "$root" "$scratch"
for file in build flow work menus local requests envelope queries closure projection strata paid answers revisit placements remote stopping invalidation purchases lifetime trace banks schedule charges summary fixture sources; do
    cmp "$x/reply-$file.tsv" "$tables/b35-reply-$file.tsv"
done
