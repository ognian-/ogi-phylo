#!/usr/bin/env bash
# Independent follow-up to the T17 direct acquisition.
set -euo pipefail
export LC_ALL=C
if (( $# != 4 )); then
  echo "usage: $0 RESULTS_ROOT MEMORY_DIR NEW_WORK_DIR REPORT_DIR" >&2
  exit 2
fi
root=$(realpath -e "$1")
parent=$(realpath -e "$2")
out=$(realpath -m "$3")
publish=$(realpath -m "$4")
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
mkdir "$out"
mkdir -p "$publish"
python3 -B "$here/t17_founder_transfer.py" "$root" "$parent" "$out"
python3 -B "$here/t17_founder_validation.py" "$root" "$parent" "$out" "$publish"
cp "$out/sealed.sha256" "$publish/t17-founders-transfer.sha256"
cp "$out/predictions.tsv" "$publish/t17-founders-transfer-predictions.tsv"
