#!/usr/bin/env bash
# Negative controls. Never edit a native output directory.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL OUTPUT_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$(realpath -e -- "$2")
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
opts=(--regions --distinguish --overlaps --reroot --exact-marks --capacity --mixed --winning --fourth)
cp -R -- "$out/reroot" "$scratch/bad"
python3 -B - "$scratch/bad/exact-marks.tsv" <<'PY'
from pathlib import Path
import sys
p = Path(sys.argv[1])
rows = p.read_text().splitlines()
id = next(i for i,row in enumerate(rows) if row.startswith('3\t2\t'))
first = rows[id].split('\t')
index = rows[0].split('\t').index('fourth_events')
events = first[index].split(',')
i = next(i for i, t in enumerate(events) if int(t.split('/')[2]) > 0)
data = events[i].split('/')
data[11] = str(int(data[11]) + 1)
events[i] = '/'.join(data)
first[index] = ','.join(events)
rows[id] = '\t'.join(first)
p.write_text('\n'.join(rows)+'\n')
PY
if "$here/a14_case.sh" "$tool" d6 verify "$scratch/bad" "${opts[@]}" >"$out/mutation.json" 2>&1; then
  echo "accepted a changed fourth moment" >&2
  exit 1
fi
grep -q 'canonical replay differs' "$out/mutation.json"
if A14_WORK=1000000 "$here/a14_case.sh" "$tool" d6 produce "$scratch/limited" \
     "${opts[@]}" >"$out/limited.json" 2>&1; then
  echo "unexpectedly completed under work cutoff" >&2
  exit 1
fi
grep -q 'work limit reached' "$out/limited.json"
test ! -e "$scratch/limited"
