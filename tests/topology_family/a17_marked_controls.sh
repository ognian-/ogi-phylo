#!/usr/bin/env bash
# Negative controls on a complete rerooted run. Use a private scratch directory.
set -euo pipefail
if (( $# != 2 )); then
  echo "usage: $0 TOOL OUTPUT_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$(realpath -e -- "$2")
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
opts=(--regions --distinguish --overlaps --reroot --exact-marks --capacity)
cp -R -- "$out/reroot" "$scratch/bad"
python3 -B - "$scratch/bad/exact-marks.tsv" <<'PY'
from pathlib import Path
import sys
p = Path(sys.argv[1])
rows = p.read_text().splitlines()
first = rows[1].split('\t')
index = rows[0].split('\t').index('projected_counts')
counts = first[index].split(',')
counts[0] = str(int(counts[0]) + 1)
first[index] = ','.join(counts)
rows[1] = '\t'.join(first)
p.write_text('\n'.join(rows)+'\n')
PY
if "$here/a14_case.sh" "$tool" d6 verify "$scratch/bad" "${opts[@]}" >"$out/mutation.json" 2>&1; then
  echo "accepted a changed projected count" >&2
  exit 1
fi
grep -q 'canonical replay differs' "$out/mutation.json"
if A14_WORK=6000000000 "$here/a14_case.sh" "$tool" d6 produce "$scratch/limited" \
     "${opts[@]}" >"$out/limited.json" 2>&1; then
  echo "unexpectedly completed under work cutoff" >&2
  exit 1
fi
grep -q 'work limit reached' "$out/limited.json"
test ! -e "$scratch/limited"
