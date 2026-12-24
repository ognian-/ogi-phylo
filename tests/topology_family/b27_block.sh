#!/usr/bin/env bash
# Private experiment using a standalone C++20 scalar/repair verifier.
set -euo pipefail
export LC_ALL=C OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
here=$(cd "$(dirname "$0")" && pwd)
py=${PYTHON:-python3}
mode=both
case ${1:-} in
    --check) exec "$py" -B "$here/b27_block_report.py" "$@" ;;
    --freeze|--continue) mode=$1; shift ;;
esac
if [[ $# != 4 && ! ( $mode == --freeze && $# == 3 ) ]]; then
    echo "usage: $0 [--check|--freeze|--continue] DATA TEMPORAL OUT TABLES" >&2
    exit 1
fi
root=$1
live=$2
out=$3
if [[ $mode != --continue ]]; then
    "$py" -B "$here/b27_block_freeze.py" "$root" "$live" "$out/frozen"
fi
[[ $mode != --freeze ]] || exit 0
tables=$4
mkdir -p "$out" "$tables"
"${CXX:-c++}" -std=c++20 -O3 -Wall -Wextra -Wpedantic "$here/b26_block.cpp" -o "$out/b26-block"
"$py" -B "$here/b27_block_run.py" "$out/b26-block" "$root" "$live" "$out"
"$py" -B "$here/b27_block_controls.py" "$out/b26-block" "$out"
"$py" -B "$here/b27_block_report.py" "$root" "$live" "$out" "$tables"
