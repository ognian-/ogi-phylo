#!/usr/bin/env bash
# Build the standalone separator index and reproduce the research receipts.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE
mode=generate
case ${1:-} in
    --check|--audit) mode=${1#--}; shift ;;
esac
[[ $# == 2 ]] || { echo "usage: $0 [--check|--audit] OUTDIR RESULTS_ROOT" >&2; exit 2; }
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A33-B33
python=${PYTHON:-python3}
dest=$(realpath -m -- "$1")
root=$(realpath -e -- "$2")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
receipts() {
    (cd -- "$1" && sha256sum --quiet -c "$tables/s33-separator-receipts.sha256")
    for f in "$tables"/s33-separator-*.tsv; do
        cmp -- "$f" "$1/${f##*/}"
    done
}
if [[ $mode == generate ]]; then
    mkdir -p -- "$dest"
    [[ -z $(find "$dest" -maxdepth 1 -mindepth 1 -print -quit) ]] ||
        { echo "expected an empty output directory" >&2; exit 2; }
    out=$dest
else
    receipts "$dest"
    out=$work/replay
    mkdir "$out"
fi
if [[ $mode != check ]]; then
    ref=${S33_TOOL:-$root/larch3-A31-B31.hrSfmI5A/repair/larch3}
    "${CXX:-c++}" -std=c++20 -O3 "$t/s33_separator.cpp" -lgmpxx -lgmp -o "$work/s33"
    "$python" -B "$t/s33_separator_run.py" "$out" --tool "$work/s33" > "$out/panel.log"
    "$python" -B "$t/s33_separator_names.py" "$out" "$work/s33" "$ref" > "$out/names.log"
    "$python" -B "$t/s33_separator_min.py" "$out" "$work/s33"
    "$python" -B "$t/s33_separator_tail.py" "$out" "$work/s33"
    "$python" -B "$t/s33_separator_clades.py" "$out" "$work/s33"
    receipts "$out"
fi
"$python" -B "$t/s33_separator_run.py" "$dest"
echo "S33 native optional-separator receipts verified"
