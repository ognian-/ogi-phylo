#!/bin/sh
# Only the independent hosted oracle needs headers ahead of cppmagic.
rs_original_std=$1
rs_original_arch=$2
rs_original_compiler=$3
shift 3
exec "$rs_original_compiler" "-I$rs_original_std" "-I$rs_original_arch" "$@"
