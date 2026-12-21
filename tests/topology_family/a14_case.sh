#!/usr/bin/env bash
# Replay one extension of a verified A13 panel. Verify the pinned input
# files here before trusting the v2 continuation envelope.
set -euo pipefail
export LC_ALL=C
if (( $# < 4 )); then
  echo "usage: $0 TOOL d2|d5|d6|d7|d8|d10 produce|verify DIR [options ...]" >&2
  exit 2
fi
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)
data=${A14_DATA:-$root/../ogi-phylo-results}
prior=${A13_RUN:-$data/larch3-A13-B13.Qmik1IPg/run}
witness=${R21_ARCHIVE:-$data/larch3-r21.e5SIe8JE}/candidate/panels
tool=$1 dest=$4
args=()
case $2 in
  d2|d5|d7|d8) panel=plan-$2; sol=$witness/validation/cold/$2/solution ;;
  d6) panel=all/plan-d6; sol=$witness/validation/cold/d6/solution ;;
  d10) panel=broad/target-d10; sol=$witness/public/cold/d10/solution; args+=(--if-better) ;;
  *) exit 2 ;;
esac
case $3 in
  produce) op=plan-topologies; option=--out ;;
  verify) op=verify-plan; option=--result ;;
  *) exit 2 ;;
esac
shift 4
(cd "$prior"; grep -F "  $panel/" "$root/publication/benchmark-a13-b13.sha256" | sha256sum --quiet -c -)
pin=$(cat "$prior/$panel"/{RESULT.json,disjoint.json,boxes.tsv,trials.tsv,visits.tsv,best.tsv,variants.tsv,common.tsv,schedule.tsv,local.tsv,passes.tsv,conditional.tsv,inside.tsv} | sha256sum)
exec "$tool" "$op" "$option" "$dest" --frontier --reuse "$prior/$panel" --extend "${pin%% *}" \
  --continue-boxes --source "$sol/witness.pb" --certificate "$sol/certificate" \
  --work "${A14_WORK:-200000000000}" --seconds "${A14_SECONDS:-1800}" "${args[@]}" "$@"
