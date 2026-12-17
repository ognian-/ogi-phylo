#!/usr/bin/env bash
# Portable E0-4 audit using only the new v6 path receipt and final class traces.
set -euo pipefail
export LC_ALL=C
umask 022
scripts=$(cd "$(dirname "$0")" && pwd)
study=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
kit="$tmp/d10-packed"
mkdir "$kit"
cp "$study/paths/all92/"{source.pb,proof.txt} "$kit/"
cp "$study/../atg-repairs.F9LZ0XcE/signal/inputs/d10/witness.pb" "$kit/"
cp "$scripts/horizons_growth_witness.json" "$kit/classes.json"
python -B - "$study/../atg-reversals.kWiz1OWq/branch/expand.json" "$kit/ids.json" <<'PY'
import json
import sys
from pathlib import Path
src, dest = map(Path, sys.argv[1:])
dest.write_text(json.dumps([i for i in json.loads(src.read_bytes())["E4"] if i in (12,13,34,48,52,53)]) + "\n")
PY
(cd "$kit" && sha256sum *.pb *.txt *.json >SHA256SUMS)
tar --sort=name --owner=0 --group=0 --numeric-owner --mtime='@0' -C "$tmp" -cf - d10-packed | gzip -n
