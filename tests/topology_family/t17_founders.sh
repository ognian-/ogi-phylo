#!/usr/bin/env bash
# Prospective T17 d10 acquisition, randomized slots, forecast, audit and controls.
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
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
mkdir "$out"
mkdir -p "$publish"
if [[ -n ${T17_PARENTS:-} ]]; then
  cp -R "$T17_PARENTS"/{seeds.txt,parents,parent-history.tsv,warm-parent-history.tsv,acquisition.tsv,warm-acquisition.tsv} "$out"
  grep -E '  (seeds.txt|.*(acquisition|parent-history).tsv)$' "$here/../../publication/A17-B17/t17-founders.sha256" |
    (cd "$out" && sha256sum --quiet -c -)
else
  python3 -B "$here/t17_founder_acquire.py" "$root" "$out" --jobs "$jobs"
  python3 -B "$here/t17_founder_acquire.py" "$root" "$out" --jobs "$jobs" --warm
fi
python3 -B "$here/t17_founder_starts.py" "$root" "$out"
for slot in natural slot{0..3}; do
  python3 -B "$here/t16_founder_paid.py" "$root" "$out/$slot"
  python3 -B "$here/t16_founder_predict.py" "$root" "$out/$slot" --jobs "$jobs"
done
python3 -B "$here/t17_founder_seal.py" "$out"
python3 -B "$here/t17_founder_grade.py" "$root" "$out" "$publish" --history
for slot in natural slot{0..3}; do
  python3 -B "$here/a15_founder_orders.py" "$root" "$out/$slot" --jobs "$jobs"
  python3 -B "$here/t16_founder_grade.py" "$root" "$out/$slot" "$out/$slot/audit"
done
python3 -B "$here/t17_founder_grade.py" "$root" "$out" "$publish"
python3 -B "$here/t17_founder_variation.py" "$root" "$out" "$publish"
python3 -B "$here/t17_founder_inventory.py" "$root" "$out" "$publish"
python3 -B "$here/t17_founder_twoended.py" "$root" "$out" "$publish"
cp "$out/forecast.sha256" "$publish/t17-founders-lock.sha256"
cp "$out/assignment.sha256" "$publish/t17-founders-assignment.sha256"
cp "$out/backgrounds.tsv" "$publish/t17-founders-backgrounds.tsv"
cp "$out/acquisition.tsv" "$publish/t17-founders-acquisition.tsv"
cp "$out/warm-acquisition.tsv" "$publish/t17-founders-warm-acquisition.tsv"
(
  cd "$out"
  sha256sum bridge.pb *.tsv *.sha256 *.txt {natural,slot{0..3}}/{actions,orders,tied,search,selected,strict,route-witnesses,audit-work}.tsv
) > "$publish/t17-founders.sha256"
