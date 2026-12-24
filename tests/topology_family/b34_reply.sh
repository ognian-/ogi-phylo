#!/usr/bin/env bash
# Replay the two charts, or reconstruct and verify their physical proofs.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=()
if [[ ${1:-} == --check ]]; then check=(--check); shift; fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A34-B34
root=$(realpath -e "$2")
if (( ! ${#check[@]} )); then mkdir -p "$1"; fi
x=$(realpath -e "$1")
a=$root/larch3-A32-B32.KvjqtxmH/enrichment
b=$root/larch3-A33-B33.E0k2xWC6/enrichment
c=$(realpath -e "$x/../enrichment")
if (( ! ${#check[@]} )); then
    [[ -z $(ls -A "$x") ]] || { echo "expected an empty reply output directory" >&2; exit 1; }
    cp "$t/b34_reply_protocol.txt" "$x/protocol.txt"
    cp "$tables/b34-reply-lock.sha256" "$x/lock.sha256"
fi
cmp "$t/b34_reply_protocol.txt" "$x/protocol.txt"
cmp "$tables/b34-reply-lock.sha256" "$x/lock.sha256"
(cd "$x" && sha256sum -c lock.sha256)
scratch=$(mktemp -d "${TMPDIR:-/tmp}/b34-reply.XXXXXXXX")
trap 'rm -r -- "$scratch"' EXIT
if (( ! ${#check[@]} )); then
    mkdir "$x/B33" "$x/B34" "$scratch/old" "$scratch/new"
    ln -s "$b/claims.tsv" "$b/packets.tsv" "$scratch/old/"
    ln -s "$c/claims.tsv" "$c/packets.tsv" "$scratch/new/"
    g++ -O2 -march=native -std=c++20 "$t/b34_reply.cpp" -lgmpxx -lgmp -o "$scratch/run"
    archive_count() { tail -1 "$1/full/batches.tsv" | cut -f8; }
    run_chart() {
        "$scratch/run" "$1" "$3/" "$(archive_count "$2")" "$(archive_count "$3")" "$scratch/$4/" "$x/$1/" |
            gzip -n -1 > "$x/$1/vectors.tsv.gz"
    }
    run_chart B33 "$a" "$b" old
    run_chart B34 "$b" "$c" new
fi
g++ -O2 -march=native -std=c++20 "$t/b34_reply_physical.cpp" -lgmpxx -lgmp -o "$scratch/check"
"${PYTHON:-python3}" -B "$t/b34_reply_verify.py" "${check[@]}" "$x" "$root" "$scratch"
for file in build flow work menus local requests envelope fixture closure projection extra answers charges summary purchases sources; do
    cmp "$x/reply-$file.tsv" "$tables/b34-reply-$file.tsv"
done
