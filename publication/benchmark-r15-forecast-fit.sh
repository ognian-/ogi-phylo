#!/usr/bin/env bash
# Keep every active checkpoint and inherited row, vary the 64 appended IDs.
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo 'usage: fit BINARY PARENT PLAN_DIR ARM CPU' >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
plan=$(realpath -e -- "$3")
case $4 in direct|displaced|joint|spectral) ;; *) exit 1 ;; esac
(cd "$plan"; sha256sum --quiet -c PLAN.sha256 inputs.sha256)
IFS=$'\t' read -r growth frame < "$plan/source.tsv"
"$here/benchmark-r15-prices-fit.sh" "$1" "$2" "$growth/HISTORY.tsv" "$frame" "$plan/$4.txt" "$plan-$4" "$5"
