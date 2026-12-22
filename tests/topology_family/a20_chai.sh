#!/usr/bin/env bash
# A20.1 exchanges plus conditional transfer to the common d10 wave-eight cover.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C
if [[ $# != 4 ]]; then
    echo "usage: $0 LARCH3 NEW_OUTPUT ARCHIVE_ROOT WAVE8_TSV" >&2
    exit 2
fi
tool=$(realpath "$1")
data=$(realpath "$3")
leaves=$(realpath "$4")
here=$(cd "$(dirname "$0")" && pwd)
mkdir "$2"
out=$(realpath "$2")
python3 "$here/a20_chai.py" "$tool" "$data" "$out/test" > "$out/test.log"
python3 "$here/a20_chai_controls.py" "$tool" "$data" "$out/test" "$out/guards"
python3 "$here/a20_chai_audit.py" "$data" "$out/test" > "$out/audit.log"
python3 "$here/a20_chai_rank.py" "$out/test"
python3 "$here/a20_chai_signed.py" "$tool" "$data" "$out/wave" "$leaves" > "$out/waudit.log"
python3 "$here/a20_chai_rank.py" "$out/wave" --wave
python3 "$here/a20_chai_locks.py" "$data" "$out/wave" > "$out/locks.log"
python3 "$here/a20_chai_reprice.py" "$data" "$out/wave" "$leaves" > "$out/replay-prices.log"
cd "$out"
find test wave -mindepth 2 -type f -print0 | sort -z | xargs -0 sha256sum > artifacts.sha256
sha256sum --check "$here/../../publication/A20-B20/chai-check.sha256"
