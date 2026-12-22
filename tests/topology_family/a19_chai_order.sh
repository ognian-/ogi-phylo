#!/usr/bin/env bash
# Optional order control following a19_chai.sh.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C
if [[ $# != 3 ]]; then
    echo "usage: $0 LARCH3 A19_SCOPE PREVIOUS_CHAI_OUTPUT" >&2
    exit 2
fi
tool=$(realpath "$1")
scope=$(realpath "$2")
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath "$3")
python3 "$here/a19_chai_order.py" "$tool" "$scope" "$out/final" "$out/orders" > "$out/orders.log"
python3 "$here/a19_chai_identity.py" "$scope" "$out"
cd "$out"
find orders -mindepth 2 -type f -print0 | sort -z | xargs -0 sha256sum > orders.sha256
sha256sum --check "$here/../../publication/A19-B19/chai-orders.sha256"
