#!/usr/bin/env bash
# Standalone experimental oracle. GMP is only linked here.
set -euo pipefail
if [ "$#" -ne 4 ]; then
    echo "usage: $0 TOOL RESULTS_ROOT NATIVE_EXPANSION_DIR NEW_DIR" >&2
    exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
mkdir "$4"
for name in audit scout; do
    suffix=
    if [ "$name" = scout ]; then suffix=_nni; fi
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror \
        "$here/a17_accept${suffix}.cpp" -lgmpxx -lgmp -o "$4/$name"
done
exec python3 -B "$here/a17_accept.py" "$@"
