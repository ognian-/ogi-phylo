#!/usr/bin/env bash
# Build the independent event checker using frozen R12. A second driver
# calls R14's partition census on the same replayed literals.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo 'usage: benchmark-r14-startmat-check.sh R12 NEW_DIR' >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
root=$(realpath -e -- "$1")
mkdir -- "$2"
out=$(realpath -e -- "$2")
src=$here/benchmark-r14-startmat-check.cpp
cd "$root/final/build"
sha256sum --quiet -c - <<'PINS'
8e11e1bcd09eab71eed88552ca167c641f7bbbb83c4098b8a21ba4b05ef6d8e2  liblarch3_core.a
539d6a824082e1fded391c9aaf00bf95fc37d94a5126a09dbf72181eb5463bab  liblarch3_runtime.a
e63b872366063e98034d734363700a1216dd6e41be0f46b2526c918842b32fbd  compile_commands.json
6101fc77a69af7747fd11066cba288922f9d1916c5b4b5b9e73d2f834c1cf120  libogi/common/libogi_io.a
202a1bcc972dd69ef7576216d427d308f3c151a341572adf5b77514545f9bb26  libogi/common/libogi_memory.a
61c1ad3049197df2a2d53c569f1e02988f980f0750276867086d0f4d06ddd3f2  ckit/libckit_core.a
56ec77c6e1cdbd61ab1a2d4923a534cc109725ab50ebbae59bb6803f42aceee4  ckit/libckit_grammar.a
PINS
# The pinned compile database uses only whitespace-free path names.
read -ra cxx <<< "$(awk -F '"' '$2=="command" && /src\/larch3_joint_profile.cpp"/{
    sub(/ -o .*/,"",$4);print $4;exit}' compile_commands.json)"
libs=(liblarch3_runtime.a liblarch3_core.a libogi/common/libogi_io.a libogi/common/libogi_memory.a
      ckit/libckit_grammar.a ckit/libckit_core.a)
coverage=("$here/benchmark-r14-startmat-coverage.cpp" "$here/../src/larch3_plateau_exchange.cpp")
sha256sum -- "$src" "$root/release/src/larch3_joint_profile.hpp" "${libs[@]}" "${coverage[@]}" \
    "$here/../src/larch3_plateau_exchange.hpp" > "$out/build.sha256"
"${cxx[@]}" -I"$root/release/src" -Wl,--gc-sections -nodefaultlibs -Wl,-z,defs,-z,now,--no-undefined \
    "$src" -o "$out/check" "${libs[@]}" -lgcc -lc
"${cxx[@]}" -Wl,--gc-sections -nodefaultlibs -Wl,-z,defs,-z,now,--no-undefined \
    "${coverage[@]}" -o "$out/coverage" "${libs[@]}" -lgcc -lc
sha256sum --quiet -c "$out/build.sha256"
