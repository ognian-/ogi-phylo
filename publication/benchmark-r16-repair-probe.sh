#!/usr/bin/env bash
# Build the observational executable against a matching production build.
set -euo pipefail
(( $# == 2 )) || { echo 'usage: benchmark-r16-repair-probe.sh BUILD NEW-DIRECTORY' >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
src=$(realpath -e -- "$here/../src")
build=$(realpath -e -- "$1")
dest=$(realpath -m -- "$2")
mkdir -- "$dest"
cd "$build"
flags=$(sed -n 's/^  "command": "\(.*\) -o .*topology_certify_branch_bank.cpp.o.*/\1/p' compile_commands.json |head -1)
[[ -n $flags ]]
awk '
  NR==1 {print "#include \"benchmark-r16-repair-probe.hpp\""}
  /buffer<subset::violation> offers/ { print "      repair_probe observation{s.map};"; ++copies }
  /const auto slot = fixed->excluded\+\+/ {
    print "        observation.record(admission, fixed->excluded + 1, full, report.survivor, violations);"
    ++probes
  }
  {print}
  END {if(copies!=1 || probes!=1)exit 1}
' "$src/topology_certify_branch_bank.cpp" >"$dest/bank.cpp"
$flags -I"$src" -I"$here" -c "$dest/bank.cpp" -o "$dest/bank.o"
read -r compiler _ <<<"$flags"
"$compiler" -O3 -Wl,--gc-sections -nodefaultlibs -Wl,-z,defs,-z,now,--no-undefined \
    CMakeFiles/larch3.dir/tools/larch3_production.cpp.o "$dest/bank.o" -o "$dest/larch3" \
    liblarch3_runtime.a liblarch3_core.a libogi/common/libogi_io.a libogi/common/libogi_memory.a \
    ckit/libckit_grammar.a ckit/libckit_core.a -lgcc -lc
sha256sum -- "$dest"/{bank.cpp,larch3} "$here"/benchmark-r16-repair-probe.{hpp,sh} >"$dest/probe.sha256"
