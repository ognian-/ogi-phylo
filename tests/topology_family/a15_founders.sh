#!/usr/bin/env bash
# From the research checkout. Use a fresh WORK directory for each run.
set -euo pipefail
export LC_ALL=C
if (( $# != 4 )); then
  echo "usage: $0 LARCH3 RESULTS_ROOT NEW_WORK_DIR REPORT_DIR" >&2
  exit 2
fi
tool=$(realpath -e "$1")
results=$(realpath -e "$2")
work=$(realpath -m "$3")
publish=$(realpath -m "$4")
mkdir "$work"
mkdir -p "$publish"
here=tests/topology_family
bash "$here/a15_founder_controls.sh" "$tool" "$work" "$results"
python3 -B "$here/a15_founder_starts.py" "$results" "$work"
python3 -B "$here/a15_founder_orders.py" "$results" "$work"
python3 -B "$here/a15_founder_native.py" "$tool" "$results" "$work"
for arm in grammar expand splice; do
  python3 -B "$here/a15_founder_$arm.py" "$results" "$work"
done
for arm in report bundles; do
  python3 -B "$here/a15_founder_$arm.py" "$results" "$work" "$publish"
done
for name in grammar expansion splice; do
  cp "$work/$name.tsv" "$publish/d10-founder-$name.tsv"
done
(
  cd "$work"
  sha256sum starts.tsv actions.tsv orders.tsv search.tsv tied.tsv start-cost.tsv \
    grammar*.tsv expanded/*.tsv expanded-witness.tsv splice*.tsv expansion.tsv \
    conflict-cost.tsv bundle-cost.tsv tools.tsv
) > "$publish/d10-founder.sha256"
