#!/usr/bin/env bash
# One matched d10 comparison on a private candidate. Replay the two receipt files alone.
set -euo pipefail
if (( $# < 5 || $# > 6 )); then
  echo "usage: $0 PRODUCER CHECKER SEED OUTPUT CPU [PASSES]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
export ROUNDS=${6:-64} VERIFY_WORK=115000000000
exec "$here/benchmark-r20-d10.sh" "$1" "$2" "$3" "$4" "$5" 160000000000 1800 75 \
  --bundle-slots 384 --edited-partners --refresh-challengers --wide-edits
