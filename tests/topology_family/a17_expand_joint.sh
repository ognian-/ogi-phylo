#!/usr/bin/env bash
# Optional after a17_expand.sh and A17 acceptance. One d10 audit, no discovery.
set -euo pipefail
out=$(realpath "$1")
joint=$(realpath "$2")
total=$(tail -1 "$joint/batches.tsv" | cut -f8)
"$out/scan" "$out/obs.txt" "$joint/repriced.tsv" "$total" - 0 >"$out/joint-screen.tsv" 2>"$out/joint-screen.log"
(cd "$out" && sha256sum joint-screen.tsv joint-screen.log | sed 's@  joint@  expansion/joint@') >"$out/d10-expand-joint.sha256"
