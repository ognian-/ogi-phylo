#!/usr/bin/env bash
# Attribute the bare-bridge cost of splitting one completed transfer.
set -euo pipefail
export LC_ALL=C
(( $# == 4 )) || { echo "usage: $0 BUILD PARENT TRANSFER NEW_DIR" >&2; exit 2; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
b=$(realpath -e -- "$1")
a=$(realpath -e -- "$2")
m=$(realpath -e -- "$3")
mkdir -- "$4"
out=$(realpath -e -- "$4")
awk -v keys="mode" -f "$here/bench-json.awk" "$m/RESULT.json" | grep -qx transfer
if grep -q '"rounds":' "$m/RESULT.json"; then
    awk -v keys="rounds" -f "$here/bench-json.awk" "$m/RESULT.json" | grep -qx 0
fi
cd "$b"
read -ra flags < <(ninja -t commands larch3 | awk '/ -c .*topology_certify_discovery_state.cpp$/ {sub(/ -MD .*/,"");print}')
libs=(liblarch3_runtime.a liblarch3_core.a libogi/common/libogi_io.a libogi/common/libogi_memory.a
      ckit/libckit_grammar.a ckit/libckit_core.a)
"${flags[@]}" -I"$here/../src" -c "$here/benchmark-r12-capacity.cpp" -o "$out/check.o"
"${flags[0]}" -Wl,--gc-sections -nodefaultlibs "$out/check.o" "${libs[@]}" -lgcc -lc -o "$out/check"
sha256sum -- "$out/check" "$a"/{source.pb,proof.txt,discovery.bin} "$m"/{source.pb,proof.txt,discovery.bin} > "$out/inputs.sha256"
PATH=/nonexistent "$out/check" "$a" "$m" > "$out/capacity.tsv" 2> "$out/summary.txt"
sha256sum --quiet -c "$out/inputs.sha256"
cat "$out/summary.txt"
