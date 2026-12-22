#!/usr/bin/env bash
# Native receipts plus the independent GMP-based numerical audit.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tool=$(realpath -e -- "$1")
mkdir -- "$2"
x=$(realpath -e -- "$2")
root=$(realpath -e -- "$3")
menus=$(realpath -e -- "$4")
a18=$root/larch3-A18-B18.gDtsiCTc
python3 -B "$t/b19_display.py" "$tool" "$x/displays" "${LARCH_DATA:-$HOME/matsen/larch/data}"
python3 -B "$t/b19_intersections.py" "$tool" "$x/sums" "$a18"
python3 -B "$t/b19_enrichment.py" "$a18/acceptance/audit" "$x" "$a18" "$menus"
python3 -B "$t/b19_native.py" "$tool" "$x" "$a18" "$menus" M first wave
python3 -B "$t/b19_separators.py" "$x" "$root" M first wave
python3 -B "$t/b19_history.py" "$x" "$root"
"${A19_AUDIT_CXX:-g++}" -O3 -std=c++20 "$t/b19_projection.cpp" -lgmpxx -lgmp -o "$x/projection"
python3 -B "$t/b19_projection.py" "$x/projection" "$x" "$root" JA PT
for file in enrichment evolution physical selection tracking history projections; do
  cmp "$x/$file.tsv" "$t/../../publication/A19-B19/b19-$file.tsv"
done
