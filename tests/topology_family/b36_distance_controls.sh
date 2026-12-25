#!/usr/bin/env bash
# Independent five-mask checks, lowered price controls and ambiguous products.
set -euo pipefail
out=$(realpath -e "$1")
base=$(realpath -e "$2")
t=$(dirname "$(realpath "$0")")
python=${PYTHON:-python3}
"$python" -B "$t/b34_distance_controls.py" "$out"
"$out/price" --controls "$out"
bad="$out/control-damaged"
mkdir "$bad"
awk -F'\t' 'BEGIN{OFS="\t"} $1==4{$10=628} {print}' "$out/control-input.tsv" >"$bad/control-input.tsv"
if "$out/price" --controls "$bad" > /dev/null 2>"$out/control-damaged.log"; then
    echo "expected rejection of altered answer" >&2
    exit 1
fi
grep -Fxq 'B35 mixed proof: wrong control minimum' "$out/control-damaged.log"
rm -- "$bad/control-input.tsv" "$bad/control-rules.tsv" "$bad/support-tests.tsv"
rmdir "$bad"
for name in b27_distance_control b29_distance_product_control b22_distance_adjacent; do
    "${CXX:-g++}" -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$t/$name.cpp" -lgmpxx -lgmp -o "$out/$name"
done
"$python" -B "$t/b27_distance_control.py" "$out/b27_distance_control" "$out/sankoff.tsv" 2>"$out/control.log"
"$out/b29_distance_product_control" "$base" "$(tail -n1 "$base"|cut -f3)" >"$out/product-control.tsv"
"$out/b22_distance_adjacent" >"$out/ports.tsv"
