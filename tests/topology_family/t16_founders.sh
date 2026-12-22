#!/usr/bin/env bash
# Anchored to A15 executables and A15 third-edit training rows.
# The prediction lock precedes every fresh third-edit scan.
set -euo pipefail
export LC_ALL=C
if (( $# < 3 || $# > 4 )); then
  echo "usage: $0 RESULTS_ROOT NEW_WORK_DIR REPORT_DIR [JOBS]" >&2
  exit 2
fi
root=$(realpath -e "$1")
out=$(realpath -m "$2")
publish=$(realpath -m "$3")
jobs=${4:-3}
mkdir "$out"
mkdir -p "$publish"
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
prefix="$here/t16_founder"
python3 -B "${prefix}_starts.py" "$root" "$out"
python3 -B "${prefix}_paid.py" "$root" "$out"
python3 -B "${prefix}_fit.py" "$root" "$out" --jobs "$jobs"
python3 -B "${prefix}_predict.py" "$root" "$out" --jobs "$jobs"
(cd "$out" && sha256sum --quiet -c forecast.sha256)
python3 -B "$here/a15_founder_orders.py" "$root" "$out" --jobs "$jobs"
for phase in grade contacts witness bridge remenu; do
  python3 -B "${prefix}_${phase}.py" "$root" "$out" "$publish"
done
python3 -B "$here/a15_founder_orders.py" "$root" "$out/bridge-replay" --jobs "$jobs"
python3 -B "${prefix}_audit.py" "$root" "$out" "$publish"
cp "$out/acquisition.tsv" "$publish/t16-founders-acquisition.tsv"
cp "$out/forecast.sha256" "$publish/t16-founders-lock.sha256"
(
  cd "$out"
  sha256sum forecast.sha256 parent-history.tsv start-cost.tsv acquisition.tsv skipped.tsv \
    actions.tsv orders.tsv search.tsv tied.tsv selected.tsv strict.tsv route-witnesses.tsv audit-work.tsv \
    bridge-*.tsv contact-*.tsv donor-*.tsv bridge-replay/{decisions,starts,orders,search,cost}.tsv
) > "$publish/t16-founders.sha256"
