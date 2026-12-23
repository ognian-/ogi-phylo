#!/usr/bin/env bash
# Standalone A26 d6 factor chart and paid response experiment.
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
certificates=$here/../../publication/A26-B26
if [[ $mode == full ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
"${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$here/a26_marked.cpp" -lgmpxx -lgmp -o "$build/chart"
PYTHONPATH="$here${PYTHONPATH:+:$PYTHONPATH}" python3 -B - "$out" "$data" "$build" "$mode" "${A26_WORKERS:-1}" <<'PY'
from pathlib import Path
import sys
import a26_marked as factors
import a26_marked_prices as prices
import a26_marked_check as verify
import a26_marked_response as response

out,data,build=map(Path,sys.argv[1:4])
panel=factors.inputs(data)
engine=build/'chart'
if sys.argv[4]=='full':
    factors.acquire(panel,out,engine,int(sys.argv[5]))
    prices.price(panel,out,out)
    response.run(data,out)
else:
    response.run(data,build)
    for t in build.glob('d6-*.tsv'):
        factors.check(t.read_bytes()==(out/t.name).read_bytes(),'changed '+t.name)
verify.audit(panel,out,engine)
PY
(cd "$out" && sha256sum --quiet -c "$certificates/d6-marked.sha256")
for f in "$certificates"/d6-*.tsv; do cmp "$f" "$out/${f##*/}"; done
cat "$out/d6-final.tsv"
