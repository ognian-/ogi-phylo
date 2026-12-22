#!/usr/bin/env bash
# Rebuild the d10 histories and all finite search receipts in an unused directory.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
    echo "Usage: $0 ARCHIVE_ROOT NEW_OUTPUT [A18_SURVIVORS]" >&2
    exit 2
fi
root=$(realpath "$1")
mkdir "$2"
out=$(realpath "$2")
here=$(cd "$(dirname "$0")" && pwd)
"${CXX:-c++}" -std=c++20 -O3 -march=native -Wall -Wextra -fPIC -shared \
    "$here/a18_condition_spr.cpp" -o "$out/contacts.so"
for name in a18_condition_seed a18_condition_contacts a18_conditioned a18_condition_pairs \
            a18_condition_hull a18_condition_check; do
    python3 "$here/$name.py" "$root" "$out" >"$out/$name.log"
done
python3 "$here/a18_condition_cover.py" "${3:-$root/larch3-A18-B18.gDtsiCTc/transfer/survivors.tsv}" "$out"
(cd "$out" && sha256sum --check "$here/../../publication/A18-B18/d10-conditioned.sha256")
