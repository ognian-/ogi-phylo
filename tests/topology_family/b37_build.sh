#!/usr/bin/env bash
set -euo pipefail
t=$(dirname "$(realpath "$0")")
mkdir -p "$1"
sed '/^int main(/,$d' "$t/b36_dependency.cpp" >"$1/dependency-core.hpp"
"${CXX:-g++}" -std=c++20 -O3 -march=native -I "$t" -I "$1" "$t/b37_dependency.cpp" -lgmpxx -lgmp -o "$1/dependency"
