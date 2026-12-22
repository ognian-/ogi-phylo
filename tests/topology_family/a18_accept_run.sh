#!/usr/bin/env bash
# Evaluate the sealed policy ledger on each complete acquisition quotient.
set -euo pipefail
d=$(realpath "$1")
here=$(cd "$(dirname "$0")" && pwd)
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/a18_accept.cpp" -lgmpxx -lgmp -o "$d/measure"
for name in N1 J N2 N3 N4; do
    before=$(awk -v panel="$name" '$1==panel && $2=="before" {print $7}' "$d/d10-accept-graphs.tsv")
    after=$(awk -v panel="$name" '$1==panel && $2=="after" {print $7}' "$d/d10-accept-graphs.tsv")
    echo "Measuring $name"
    "$d/measure" "$d/$name" "$before" "$after" >"$d/$name.meter"
done
