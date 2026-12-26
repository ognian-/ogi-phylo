#!/usr/bin/env bash
# Standalone C++20 verification. The optional audit also binds the packet
# to the original archive and exercises damage checks without the digest.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE A13_RUN R21_ARCHIVE
umask 077
here=$(dirname "$(realpath "$0")")
root=$(dirname "$(dirname "$here")")
audit=0
if [[ ${1:-} == --audit && $# -le 2 ]]; then
    audit=1
    data=$(realpath -e "${2:-$root/../ogi-phylo-results}")
elif (( $# )); then
    echo "usage: $0 [--audit [RESULTS_ROOT]]" >&2
    exit 2
fi
(cd "$root"; sha256sum --quiet -c publication/A38-B38/methods.sha256)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
"${CXX:-g++}" -std=c++20 -O3 -Wall -Wextra -Werror "$here/a38_verify.cpp" -o "$work/check"
"$work/check" <"$here/a38_quartets.txt"
if (( audit )); then
    (cd "$data"; sha256sum --quiet -c "$here/a38_inputs.sha256")
    "${PYTHON:-python3}" -B "$here/a38_packet.py" "$data" >"$work/current.txt"
    cmp "$here/a38_quartets.txt" "$work/current.txt"
    "${PYTHON:-python3}" -B "$here/a38_packet_test.py" "$work/check" "$work/current.txt"
    echo "d10 packet reproduced from the original allocation model"
fi
