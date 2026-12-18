#!/usr/bin/env bash
# Build the one-off historical control against the matching production build.
# Use the same compiler and flags as the production_branch unit test.
set -euo pipefail
export LC_ALL=C
(( $# == 4 )) || {
    echo 'usage: benchmark-r14-branch-history.sh PRODUCTION_BUILD V6_CERTIFICATE OUTPUT CPU' >&2
    exit 2
}
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
build=$(realpath -e -- "$1")
certificate=$(realpath -e -- "$2")
out=$(realpath -m -- "$3")
[[ $4 =~ ^[0-9]+$ ]] || exit 2
mkdir -- "$out"
cd "$build"
flags=$(sed -n 's/^  "command": "\(.*\) -o .*production_branch.cpp.o.*/\1/p' compile_commands.json | head -1)
read -ra compiler <<<"$flags"
[[ -n ${compiler[0]:-} ]] || { echo 'configure with tests and compile_commands.json' >&2; exit 1; }
taskset -c "$4" "${compiler[@]}" -I"$here/../src" -c "$here/benchmark-r14-branch-history.cpp" -o "$out/history.o"
taskset -c "$4" "${compiler[0]}" -O3 -Wl,--gc-sections -nodefaultlibs -Wl,-z,defs,-z,now,--no-undefined \
    "$out/history.o" -o "$out/history" liblarch3_runtime.a liblarch3_core.a libogi/common/libogi_io.a \
    libogi/common/libogi_memory.a ckit/libckit_grammar.a ckit/libckit_core.a -lgcc -lc
cd "$out"
mkdir historical-seed
cd historical-seed
cp "$certificate/source.pb" .
sha256sum -- "$out/history" "$certificate"/{proof.txt,source.pb} >inputs.sha256
printf '%q ' taskset -c "$4" env PATH=/nonexistent "$out/history" "$certificate" >harvest.cmd
taskset -c "$4" env PATH=/nonexistent "$out/history" "$certificate" >harvest.stdout 2>harvest.stderr
sha256sum --check --quiet inputs.sha256
sha256sum -- source.pb proof.txt discovery.bin inputs.sha256 harvest.{cmd,stdout,stderr} >files.sha256
