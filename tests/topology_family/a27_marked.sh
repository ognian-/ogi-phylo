#!/usr/bin/env bash
# Standalone A27 named d6 upper-bound progression at score 853.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
mode=full
if [[ ${1:-} == --check ]]; then mode=frozen; shift; fi
if (( $# < 1 || $# > 2 )); then
  echo "usage: $0 [--check] OUTPUT_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
certificates=$here/../../publication/A27-B27
if [[ $mode == full ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
for version in 26 27; do
  "${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$here/a${version}_marked.cpp" -lgmpxx -lgmp -o "$build/a$version"
done
PYTHONPATH="$here${PYTHONPATH:+:$PYTHONPATH}" python3 -B - "$out" "$data" "$build" "$mode" <<'PY'
from pathlib import Path
import sys
import a27_marked as prices
import a27_marked_check as verify

out,data,build=map(Path,sys.argv[1:4])
panel=prices.setup(data)
if sys.argv[4]=='full':prices.run(panel,out,build/'a27',build/'a26')
verify.audit(panel,out,build/'a27',build/'a26')
PY
(cd "$out" && sha256sum --quiet -c "$certificates/d6-marked.sha256")
for f in "$certificates"/d6-*.tsv; do cmp "$f" "$out/${f##*/}"; done
cat "$out/d6-final.tsv"
