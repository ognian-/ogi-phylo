#!/usr/bin/env bash
# S32 optional separator study. Self-contained Python grammar and external checks.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE
mode=generate
case ${1:-} in
    --check|--audit) mode=${1#--}; shift ;;
esac
[[ $# == 2 ]] || { echo "usage: $0 [--check|--audit] OUTDIR RESULTS_ROOT" >&2; exit 2; }
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A32-B32
python=${PYTHON:-python3}
dest=$(realpath -m -- "$1")
root=$(realpath -e -- "$2")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
if [[ $mode == generate ]]; then
    mkdir -p -- "$dest"
    [[ -z $(find "$dest" -maxdepth 1 -mindepth 1 -print -quit) ]] ||
        { echo "expected an empty output directory" >&2; exit 2; }
    tool=${S32_TOOL:-$root/larch3-A31-B31.hrSfmI5A/repair/larch3}
    "$python" -B "$t/s32_separator_native.py" "$tool" "$dest" > "$dest/native.log"
    "$python" -B "$t/s32_separator_compile.py" "$dest" > "$dest/compile.log"
    "$python" -B "$t/s32_separator_study.py" "$dest" > "$dest/study.log"
fi
if [[ $mode != check ]]; then
    "${CXX:-c++}" -std=c++20 -O3 "$t/s32_separator_scores.cpp" -lgmpxx -lgmp -o "$work/scores"
    if [[ $mode == audit ]]; then
        "$work/scores" "$dest" "$work"
        for name in sites scores; do
            cmp -- "$work/s32-separator-$name.tsv" "$dest/s32-separator-$name.tsv"
        done
        "$python" -B "$t/s32_separator_study.py" "$dest" --audit
    else
        "$work/scores" "$dest" "$dest"
    fi
fi
(cd "$dest" && sha256sum --quiet -c "$tables/s32-separator-receipts.sha256")
for file in "$tables"/s32-separator-*.tsv; do
    cmp -- "$file" "$dest/${file##*/}"
done
"$python" -B "$t/s32_separator_receipts.py" "$dest"
echo "S32 exact optional separators verified"
