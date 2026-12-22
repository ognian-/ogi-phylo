#!/usr/bin/env bash
# A19.1 from the frozen Chai observations through independent audit and replay.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C
if [[ $# != 3 ]]; then
    echo "usage: $0 LARCH3 A19_SCOPE NEW_OUTPUT_DIRECTORY" >&2
    exit 2
fi
tool=$(realpath "$1")
scope=$(realpath "$2")
here=$(cd "$(dirname "$0")" && pwd)
mkdir "$3"
out=$(realpath "$3")
python3 "$here/a19_chai.py" "$tool" "$scope" "$out/final" > "$out/primary.log"
python3 "$here/a19_chai_audit.py" "$scope" "$out/final" > "$out/primary-audit.log"
python3 "$here/a19_chai_controls.py" "$tool" "$scope" "$out/final" "$out/controls" > "$out/controls.log"
python3 "$here/a19_chai_pivots.py" "$tool" "$scope" "$out/final" "$out/pivots" > "$out/pivots.log"
python3 "$here/a19_chai_pivots.py" "$tool" "$scope" "$out/final" "$out/pivots" --audit > "$out/pivots-audit.log"
python3 "$here/a19_chai_prefix.py" "$scope" "$out/final" "$out" > "$out/prefix.log"
cd "$out"
find final pivots -mindepth 2 -type f -print0 | sort -z | xargs -0 sha256sum > artifacts.sha256
sha256sum --check "$here/../../publication/A19-B19/chai.sha256"
