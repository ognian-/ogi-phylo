#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
printf 'case\tarm\tincidence\tpositive\tuniversal\tselected_incidence\tpaid\thits\tretained_n\tden\n'
for dir; do
    IFS=$'\t' read -r src frame <"$dir/source.tsv"
    (cd -- "$dir";sha256sum --quiet -c PLAN.sha256 inputs.sha256)
    awk -v frame="$frame" -v label="$(basename "$dir")" -f "$here/benchmark-r15-forecast-allocate.awk" \
      "$dir"/{violations.tsv,direct.txt,BATCH.tsv} "$src/HISTORY.tsv"
done
