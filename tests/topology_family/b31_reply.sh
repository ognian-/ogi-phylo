#!/usr/bin/env bash
# Full replay uses the pre-B31 fit. It never refits from the test hours.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=()
if [[ ${1:-} == --check ]]; then check=(--check); shift; fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
t=$(cd "$(dirname "$0")" && pwd -P)
tables=$t/../../publication/A31-B31
root=$(realpath -e "$2")
if (( ! ${#check[@]} )); then mkdir -p "$1"; fi
x=$(realpath -e "$1")
a=$root/larch3-A29-B29.mhdFDpuN/enrichment
b=$root/larch3-A30-B30.H0IyfLus/enrichment
c=$(realpath -e "$x/../enrichment")
if (( ! ${#check[@]} )); then
    [[ -z $(ls -A "$x") ]] || { echo "expected an empty reply output directory" >&2; exit 1; }
    cp "$t/b31_reply_protocol.txt" "$x/protocol.txt"
    for file in calibration fit policy commit; do
        cp "$tables/b31-reply-$file.tsv" "$x/reply-$file.tsv"
    done
fi
cmp "$t/b31_reply_protocol.txt" "$x/protocol.txt"
for file in calibration fit policy commit; do
    cmp "$x/reply-$file.tsv" "$tables/b31-reply-$file.tsv"
done
"${PYTHON:-python3}" -B - "$t" "$x" <<'PY'
from pathlib import Path
import sys
sys.path.insert(0,sys.argv[1])
from b31_reply_fit import commitment, make_fit
if not __debug__:
    raise RuntimeError('checking requires Python assertions')
work = Path(sys.argv[2])
commitment(work, True)
make_fit(work, True)
PY
if (( ! ${#check[@]} )); then
    scratch=$(mktemp -d "$x/.native.XXXXXXXX")
    trap 'rm -r -- "$scratch"' EXIT
    mkdir "$x/B30" "$x/B31" "$scratch/old" "$scratch/new"
    ln -s "$b/claims.tsv" "$b/packets.tsv" "$scratch/old/"
    ln -s "$c/claims.tsv" "$c/packets.tsv" "$scratch/new/"
    g++ -std=c++20 "$t/b31_reply_fixture.cpp" -lgmpxx -lgmp -o "$scratch/fixture"
    "$scratch/fixture"
    g++ -O2 -march=native -std=c++20 "$t/b31_reply.cpp" -lgmpxx -lgmp -o "$scratch/run"
    archive_count() { tail -1 "$1/full/batches.tsv" | cut -f8; }
    "$scratch/run" B30 "$a/" "$b/" "$(archive_count "$a")" "$(archive_count "$b")" \
        "$scratch/old/" "$x/B30/" - -
    "$scratch/run" B31 "$a/" "$c/" "$(archive_count "$b")" "$(archive_count "$c")" \
        "$scratch/new/" "$x/B31/" "$x/B30/" "$x/reply-policy.tsv"
fi
"${PYTHON:-python3}" -B "$t/b31_reply_verify.py" "${check[@]}" "$x" "$root"
for file in build flow work menus transfer routes methods invalid support sources obstruction; do
    cmp "$x/reply-$file.tsv" "$tables/b31-reply-$file.tsv"
done
