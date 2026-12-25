#!/usr/bin/env bash
# A35 d6 named optimum upper at certified score 853.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1
mode=full
case ${1:-} in
  --check) mode=check; shift ;;
  --audit) mode=audit; shift ;;
esac
if (( $# != 2 )); then
  echo "usage: $0 [--check|--audit] OUTDIR RESULTS_ROOT" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
published=$here/../../publication/A35-B35
data=$(realpath -e -- "$2")
if [[ $mode == full ]]; then
  mkdir -p -- "$1"
  if compgen -G "$1/d6-*" > /dev/null; then
    echo "new run requires an output directory without d6-* files" >&2
    exit 2
  fi
fi
out=$(realpath -e -- "$1")
if [[ $mode != full ]]; then
  (cd "$out" && sha256sum --quiet -c "$published/d6-marked.sha256")
fi
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
for part in star left price; do
  unit=a35_d6_${part}
  if [[ $part == left ]]; then unit=a31_d6_left; fi
  if [[ $mode == check && $part == left ]]; then continue; fi
  flags=()
  # Enable the host's bit-deposit instruction on x86-64 where available.
  if [[ $part == star && $(uname -m) == x86_64 ]]; then flags=(-march=native); fi
  "${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "${flags[@]}" "$here/$unit.cpp" \
    -lgmpxx -lgmp -o "$build/$part"
done
export PYTHONPATH="$here${PYTHONPATH:+:$PYTHONPATH}"
"${PYTHON:-python3}" -B - "$out" "$data" "$build" "$mode" <<'PY'
from pathlib import Path
import sys
from a35_d6 import campaign

out,data,build=map(Path,sys.argv[1:4])
campaign(data,out,build,sys.argv[4])
PY
(cd "$out" && sha256sum --quiet -c "$published/d6-marked.sha256")
for f in "$published"/d6-*.tsv; do cmp "$f" "$out/${f##*/}"; done
cat "$out/d6-final.tsv"
