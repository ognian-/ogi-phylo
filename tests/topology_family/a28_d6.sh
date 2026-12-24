#!/usr/bin/env bash
# Named d6 optimum-count upper bound at 853, on the pinned A27 partition.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1
mode=full
if [[ ${1:-} == --check ]]; then mode=frozen; shift; fi
if (( $# != 2 )); then
  echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
published=$here/../../publication/A28-B28
data=$(realpath -e -- "$2")
if [[ $mode == full ]]; then
  mkdir -p -- "$1"
  if compgen -G "$1/d6-*" > /dev/null; then
    echo "new run requires an output directory without d6-* files" >&2
    exit 2
  fi
fi
out=$(realpath -e -- "$1")
if [[ $mode == frozen ]]; then
  (cd "$out" && sha256sum --quiet -c "$published/d6-marked.sha256")
fi
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
"${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$here/a27_marked.cpp" -lgmpxx -lgmp -o "$build/a27"
"${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$here/a28_d6_right.cpp" -o "$build/dual"
export PYTHONPATH="$here${PYTHONPATH:+:$PYTHONPATH}"
"${PYTHON:-python3}" -B - "$out" "$data" "$build" "$mode" <<'PY'
from pathlib import Path
import sys
import a28_d6 as prices

out,data,build=map(Path,sys.argv[1:4])
p=prices.sources(data)
if sys.argv[4]=='full':
    prices.run(p,build/'a27',out)
import a28_d6_check as verify
verify.literal(build/'a27')
verify.audit(p,out,build/'a27')
PY
(cd "$out" && sha256sum --quiet -c "$published/d6-marked.sha256")
for f in "$published"/d6-*.tsv; do cmp "$f" "$out/${f##*/}"; done
cat "$out/d6-final.tsv"
