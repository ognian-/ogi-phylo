#!/usr/bin/env bash
# The supplied root is a new campaign directory with (optionally) a founder subdirectory.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
if (( $# != 3 )); then
  echo "usage: $0 RESULTS_ROOT T18_FOUNDER_DIR OUTPUT_ROOT" >&2
  exit 2
fi
root=$(realpath -e "$1")
founder=$(realpath -e "$2")
mkdir -p "$3"
out=$(realpath -e "$3")
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A18-B18
python3 -B "$here/t18_walk.py" "$root" "$out/walk"
python3 -B "$here/t18_lock.py" "$root" "$out/walk"
cmp "$out/walk/lock.tsv" "$tables/t18-walk-lock.tsv"
python3 -B "$here/t18_grade.py" "$root" "$out/walk"
python3 -B "$here/t18_report.py" "$out/walk"
python3 -B "$here/t18_reserve.py" "$root" "$founder" "$out/reserve"
cmp "$out/reserve/lock.tsv" "$tables/t18-reserve-lock.tsv"
python3 -B "$here/t18_reserve_grade.py" "$root" "$out/reserve"
python3 -B "$here/t18_small.py" "$out"
python3 -B "$here/t18_reuse.py" "$root" "$out/reserve"
for file in primary summary walks audits; do
  cmp "$out/walk/$file.tsv" "$tables/t18-walk-$file.tsv"
done
for file in summary graded reuse; do
  cmp "$out/reserve/$file.tsv" "$tables/t18-reserve-$file.tsv"
done
(cd "$out" && sha256sum --quiet -c "$tables/t18-walk.sha256")
