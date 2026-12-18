#!/usr/bin/env bash
# Reuse exactly the R16 zero-edge suppression and dictionary. Replace
# only the aggregate print method by a row per differing production.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo "usage: $0 ARCHIVE_ROOT NEW_DIR" >&2; exit 1; }
A=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
mkdir -- "$2"
d=$(realpath -e -- "$2")
cd "$here"
cp benchmark-r16-startmat-build.sh "$d/"
awk '/^  bool print\(/ { skip=1; while ((getline s < "benchmark-r17-startmat-incidence.inc")>0)print s; next }
     skip && /^  }$/ {skip=0;next}
     /^  printf\("view/ {print "  puts(\"view\\towner\\tcover\\trule\\tnames\\tarity\\tshared_cover\\tpresence\");";header=1;next}
     header && /^  puts\(""/ {header=0;next}
     !skip && !header' benchmark-r16-startmat-private.cpp > "$d/benchmark-r16-startmat-private.cpp"
"$d/benchmark-r16-startmat-build.sh" "$A/larch3-r14.Gf6cTdtK" "$d/incidence"
# Keep the frozen R12 checks and column summation. The run script pins d4
# named observation and reference hashes, replacing Startmat-specific shape.
sed 's/p.leaves != 33039 || p.scores.size() != 29903/!p.leaves || p.scores.size() != 3221/' \
  benchmark-r14-startmat-check.cpp > "$d/benchmark-r14-startmat-check.cpp"
# Reuse the pinned private build without the unrelated coverage executable.
sed '/^coverage=/,$d' benchmark-r14-startmat-check.sh > "$d/check.sh"
sed -n '/^"\${cxx\[@\]}" -I/,+1p' benchmark-r14-startmat-check.sh >> "$d/check.sh"
bash "$d/check.sh" "$A/larch3-r12.SDetaCcP" "$d/checker"
test -x "$d/checker/check"
sha256sum -- "$d/checker/check" "$d/incidence/private" "$d"/*.cpp > "$d/build.sha256"
