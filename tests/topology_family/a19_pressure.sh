#!/usr/bin/env bash
# Replay the signed screen and its price census. Cross-check with a19_pressure.py.
set -euo pipefail
export LC_ALL=C
tool=$(realpath -e -- "$1")
root=$(realpath -e -- "$3")
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd "$out"
ledger=$root/larch3-A18-B18.gDtsiCTc/transfer/survivors.tsv
echo "1c01aeb3d0fbf77601b00be729e1c88e59f8dbddde365bef195b18978a8f38c8  $ledger" | sha256sum -c -
sha256sum "$tool" >tool.sha256
replay() {
  local data=$1 dir=$2 suite=validation
  shift 2
  if [[ $data == d10 ]]; then suite=public; fi
  local base=$root/larch3-r21.e5SIe8JE/candidate/panels/$suite/cold/$data/solution
  local args=(--source "$base/witness.pb" --certificate "$base/certificate"
              --memory-mib 1024 --work 8000000000000 --seconds 600 "$@")
  "$tool" plan-topologies "${args[@]}" --out "$dir" >"$dir.plan.json"
  "$tool" verify-plan "${args[@]}" --result "$dir" >"$dir.verify.json"
}
for data in d2 d6 d10; do replay "$data" "$data" --pressure-census; done
for arm in bridge once-subsets fixed-subsets once fixed; do
  replay d10 "$arm" --pressure "$ledger" --pressure-arm "$arm"
done
