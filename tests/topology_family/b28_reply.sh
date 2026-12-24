#!/usr/bin/env bash
# Replay after B28 enrichment. --check reads the archive and source ledgers.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=()
if [[ ${1:-} == --check ]]; then check=(--check); shift; fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A28-B28
root=$(realpath -e "$2")
if (( ! ${#check[@]} )); then mkdir -p "$1"; fi
x=$(realpath -e "$1")
b=$(realpath -e "$x/../enrichment")
a=$root/larch3-A27-B27.vrbzyRru/enrichment
if (( ! ${#check[@]} )); then
    [[ -z $(ls -A "$x") ]] || { echo "expected an empty reply output directory" >&2; exit 1; }
    scratch=$(mktemp -d "$x/.native.XXXXXXXX")
    trap 'rm -rf -- "$scratch"' EXIT
    mkdir "$scratch/old" "$scratch/new"
    ln -s "$a/claims.tsv" "$a/packets.tsv" "$scratch/old/"
    ln -s "$b/claims.tsv" "$b/packets.tsv" "$scratch/new/"
    cp "$t/b28_reply_protocol.txt" "$x/protocol.txt"
    count() { tail -1 "$1/full/batches.tsv" | cut -f8; }
    for module in reply reader; do
        g++ -O2 -march=native -std=c++20 "$t/b28_$module.cpp" -lgmpxx -lgmp -o "$scratch/$module"
    done
    "$scratch/reply" "$tables/../strassen/d10-interfaces.tsv" "$a/" "$b/" \
        "$(count "$root/larch3-A26-B26.aSa3Lwr5/enrichment")" "$(count "$a")" "$(count "$b")" \
        "$scratch/old/" "$scratch/new/" "$x/"
    "$scratch/reader" "$root/larch3-A19-B19.eMcgLgLA/enrichment/obs.txt" \
        "$a/full/restricted.tsv" "$(count "$a")" "$b/donors.tsv" "$x/"
fi
cmp "$t/b28_reply_protocol.txt" "$x/protocol.txt"
python3 -B "$t/b28_reply_verify.py" "${check[@]}" "$x" "$root"
for name in reply-{cases,actions,costs,cuts,retained,transfer,portfolios,examples,sources} reader-{counts,donors,bank}; do
    cmp "$x/$name.tsv" "$tables/b28-$name.tsv"
done
