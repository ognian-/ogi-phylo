#!/usr/bin/env bash
# Rebuild the portable d10 distance package from the sibling archives.
set -euo pipefail
export LC_ALL=C
umask 022
scripts=$(cd "$(dirname "$0")" && pwd)
study=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
kit="$tmp/d10-paths"
mkdir "$kit"
cp "$study/branch/issued/"{source.pb,proof.txt} "$kit/"
cp "$study/../atg-repairs.F9LZ0XcE/signal/inputs/d10/witness.pb" "$kit/"
cp "$study/growth/"{multi,cords,expand,cases}.json "$kit/"
cp "$scripts/reversals_dual_witness.json" "$kit/paths.json"
python -B - "$study/branch/expand.json" "$kit/remaining.json" <<'PY'
import json
import sys
from pathlib import Path
src, dest = map(Path, sys.argv[1:])
dest.write_text(json.dumps(json.loads(src.read_bytes())["unresolved"]) + "\n")
PY
(cd "$kit" && sha256sum *.pb *.txt *.json >SHA256SUMS)
tar --sort=name --owner=0 --group=0 --numeric-owner --mtime='@0' -C "$tmp" -cf - d10-paths | gzip -n
