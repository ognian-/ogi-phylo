#!/usr/bin/env bash
# Exact terminal and source replay, forecast locks and exploratory walks.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
if [[ ${1:-} == --check && $# == 2 ]]; then
  manifest="$here/../../publication/A18-B18/t18-founder.sha256"
  cd "$2"
  for file in "$manifest" sealed.sha256 witnesses.sha256; do
    sha256sum --quiet -c "$file"
  done
  (cd validation && sha256sum --quiet -c lock.sha256)
  exit 0
fi
if (( $# < 3 || $# > 4 )); then
  echo "usage: $0 RESULTS_ROOT NEW_WORK_DIR REPORT_DIR [JOBS] or --check WORK_DIR" >&2
  exit 2
fi
root=$(realpath -e "$1")
out=$(realpath -m "$2")
publish=$(realpath -m "$3")
jobs=${4:-1}
mkdir "$out"
mkdir -p "$publish"
python3 -B "$here/t18_founder_acquire.py" "$root" "$out" --jobs "$jobs"
python3 -B "$here/t18_founder_addresses.py" "$root" "$out"
python3 -B "$here/t18_founder_predict.py" "$root" "$out"
python3 -B "$here/t18_founder_grade.py" "$root" "$out" "$publish"
for control in main sensitivity; do
  options=()
  if [[ $control == sensitivity ]]; then options+=(--controls); fi
  python3 -B "$here/t18_founder_walk.py" "$root" "$out" "$publish" "${options[@]}"
  python3 -B "$here/t18_founder_walk.py" "$root" "$out" "$publish" "${options[@]}" --finish
done
python3 -B "$here/t18_founder_replication.py" "$root" "$out" "$publish"
python3 -B "$here/t18_founder_terminal.py" "$root" "$out" "$publish"
python3 -B "$here/t18_founder_terminal.py" "$root" "$out" "$publish" --full
python3 -B "$here/t18_founder_escape.py" "$root" "$out" "$publish"
python3 -B "$here/t18_founder_links.py" "$root" "$out" "$publish"
python3 -B "$here/t18_founder_review.py" "$out" "$publish"
for f in acquisition dictionary reservations; do
  cp "$out/$f.tsv" "$publish/t18-founder-$f.tsv"
done
cp "$out/sealed.sha256" "$publish/t18-founder-lock.sha256"
cp "$out/validation/lock.sha256" "$publish/t18-founder-validation.sha256"
(
  cd "$out"
  find . -type f -name '*.pb' -print0 | sort -z | xargs -0 sha256sum > witnesses.sha256
  sha256sum *.tsv *.sha256 *.txt validation/{*.tsv,*.sha256,*.txt}
) > "$publish/t18-founder.sha256"
