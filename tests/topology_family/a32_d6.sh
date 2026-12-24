#!/usr/bin/env bash
# A32 d6 named optimum upper at certified score 853.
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
published=$here/../../publication/A32-B32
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
for part in left join; do
  tag=a32
  if [[ $part == left ]]; then tag=a31; fi
  "${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$here/${tag}_d6_$part.cpp" \
    -lgmpxx -lgmp -o "$build/$part"
done
export PYTHONPATH="$here${PYTHONPATH:+:$PYTHONPATH}"
"${PYTHON:-python3}" -B - "$out" "$data" "$build" "$mode" <<'PY'
from pathlib import Path
import sys
import a32_d6 as prices
from a32_d6_check import audit
from a32_d6_literal import literal

out,data,build=map(Path,sys.argv[1:4])
mode=sys.argv[4]
literal(build)
p,infos,groups=prices.premises(data)
if mode=='full':prices.fresh(p,infos,groups,out,build)
audit(p,infos,groups,out,build,mode!='check')
PY
(cd "$out" && sha256sum --quiet -c "$published/d6-marked.sha256")
for f in "$published"/d6-*.tsv; do cmp "$f" "$out/${f##*/}"; done
cat "$out/d6-final.tsv"
