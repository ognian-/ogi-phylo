#!/usr/bin/env bash
# Build the d10 E>=5 proof kit from the preceding Reversals study.
set -euo pipefail
export LC_ALL=C
umask 022
scripts=$(cd "$(dirname "$0")" && pwd)
source_study=$(realpath "${1:?reversals study}")
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
bash "$scripts/reversals_kit.sh" "$source_study" | tar -xzf - -C "$stage"
kit=$stage/d10-e5
mv "$stage/d10-paths" "$kit"
cp "$scripts/horizons_growth_witness.json" "$kit/classes.json"
(cd "$kit" && sha256sum *.pb *.txt *.json >SHA256SUMS)
tar --sort=name --owner=0 --group=0 --numeric-owner --mtime='@0' -C "$stage" -cf - d10-e5 | gzip -n
