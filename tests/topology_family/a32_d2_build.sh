#!/usr/bin/env bash
# Use the same compiler, headers and runtime as the research tool.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(cd "$here/../.." && pwd -P)
build=$1
cache_value() { sed -n "s|^$1:[A-Z]*=||p" "$build/CMakeCache.txt"; }
compiler=$(cache_value CMAKE_CXX_COMPILER)
ogi=$(cache_value LARCH3_LIBOGI_SOURCE)
ckit=$(cache_value LARCH3_CKIT_SOURCE)
"$compiler" -std=c++26 -freflection -nostdinc++ -fno-exceptions -fno-rtti -O3 -DNDEBUG \
    -DOGI_STRICT_RUNTIME=1 -DOGI_CONTAINER_OBSERVABILITY=0 -D_GNU_SOURCE \
    -I"$root/include" -I"$ogi/common/include" -I"$build/libogi/generated/include" \
    -I"$ogi/cppmagic/include" -I"$ckit/include" "$here/a32_d2_${3:-tail}.cpp" \
    "$build"/{liblarch3_runtime,liblarch3_core,libogi/common/libogi_io,ckit/libckit_grammar,ckit/libckit_core,libogi/common/libogi_natural,libogi/common/libogi_memory}.a \
    -o "$2"
