#!/usr/bin/env bash
# The supplied reserve and the two deletion directions are proof inputs.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL RUN" >&2
  exit 2
fi
tool=$(realpath -e -- "$1")
run=$(realpath -e -- "$2")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
pub=$here/../../publication/A16-B16
list=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2
reject() {
  local name=$1 dir=$2 request=$3 error=$4 step=$5
  if "$here/a14_case.sh" "$tool" d10 "$step" "$dir" --transfer "$request" --priority "$list" \
      > "$tmp/$name.log" 2>&1; then
    echo "$name accepted" >&2
    exit 1
  fi
  grep -F "$error" "$tmp/$name.log"
}
reject wrong-order "$run/held-up" "$pub/d10-transfer-held.tsv" "canonical replay differs" verify
cp -R -- "$run/cold-meet" "$tmp/tampered"
awk -F '\t' 'BEGIN { OFS="\t" } $4=="meet" && !changed { $6="-"; changed=1 } { print }
             END { if (!changed) exit 1 }' "$run/cold-meet/transfer-joint.tsv" > "$tmp/tampered/transfer-joint.tsv"
reject missing-bans "$tmp/tampered" "$pub/d10-transfer-cold-meet.tsv" "canonical replay differs" verify
printf 'box\tgrow\tbundle\tomissions\tcombine\tpriority\n196\t8\t12\t0\t1\t-\n' > "$tmp/request.tsv"
reject zero-cap "$tmp/stopped" "$tmp/request.tsv" "omission limits" produce
[[ ! -e $tmp/stopped ]] && ! compgen -G "$tmp/stopped.tmp.*" > /dev/null
