#!/usr/bin/env bash
# Build the research-only offline partition census against archived R14.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo 'usage: benchmark-r15-startmat-build.sh R14 NEW_DIR' >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
root=$(realpath -e -- "$1")
mkdir -- "$2"
out=$(realpath -e -- "$2")
src=$here/benchmark-r15-startmat-private.cpp
cd "$root/final/build"
sha256sum --quiet -c - <<'PINS'
3c66d54dff4d23df430414be8543bf064abc8a61f04a93a2bb9d35a24dc29047  ../../release/src/larch3_plateau_exchange.cpp
b558875c175103e0c697ca5e90f59f124348ee3165dea865fa308a4719eb3912  ../../release/src/larch3_plateau_exchange.hpp
24e7c366e60eed96f065e28dfb967853e8f6528b32a0b1a01a115b0a04880f52  ckit/libckit_core.a
fbcda62a4d8f9c2aeb93c8e580a5efb232f08ad1fc4a76d77855ea105f989141  ckit/libckit_grammar.a
6ad9394ae83ba7d740ad027d4d42c78962486ca69cffb21495bdb4229a54bf5e  compile_commands.json
9f5662bd73cc5e7fe6ebbcbb35ed614284a5ed9dff1c4c126d80c6bade1088be  liblarch3_core.a
7f0a1c83177f5d6fd01a9a3c22319868f0e26ff2c838e88f6fe5b5ff05e5fd9c  liblarch3_runtime.a
1287dd77028152b6430b5f1ae10c5a24c65de6393499ae6cecdcab01974fb96d  libogi/common/libogi_io.a
4bfbcd3b0a188ab5afcfaa423b4061aecbc0ea2bcf801aa81bbca3434173706c  libogi/common/libogi_memory.a
PINS
read -ra cxx <<< "$(awk -F '"' '$2=="command" && /src\/larch3_plateau_exchange.cpp"/{
    sub(/ -o .*/,"",$4);print $4;exit}' compile_commands.json)"
libs=(liblarch3_runtime.a liblarch3_core.a libogi/common/libogi_io.a libogi/common/libogi_memory.a
      ckit/libckit_grammar.a ckit/libckit_core.a)
sha256sum -- "$src" "${libs[@]}" "$root/release/src"/larch3_plateau_exchange.{cpp,hpp} > "$out/build.sha256"
"${cxx[@]}" -I"$root/release/src" -Wl,--gc-sections -nodefaultlibs -Wl,-z,defs,-z,now,--no-undefined \
    "$src" -o "$out/private" "${libs[@]}" -lgcc -lc
sha256sum --quiet -c "$out/build.sha256"
