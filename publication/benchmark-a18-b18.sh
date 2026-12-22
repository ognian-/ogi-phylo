#!/usr/bin/env bash
# Full research campaign. Reuse the pinned observational cohort by default.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A18-B18
t=$pub/../tests/topology_family
if [[ ${1:-} == --check && $# -le 2 ]]; then
  root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
  cd "$root/larch3-A18-B18.gDtsiCTc"
  sha256sum --quiet -c "$pub/benchmark-a18-b18.sha256" "$tables/d10-expand.sha256" "$tables/t18-walk.sha256"
  for item in d2:d2-ledgers capacity:d6-mixed transfer:d10-transfer conditioned:d10-conditioned \
              acceptance:d10-accept-lock acceptance:d10-accept-results; do
    (cd "${item%:*}" && sha256sum --quiet -c "$tables/${item#*:}.sha256")
  done
  bash "$t/t18_founders.sh" --check "$PWD/founder"
  python3 -B "$t/t18_small.py" "$PWD"
  echo "Archived A18/B18 and T18 hashes and lock controls verified"
  exit 0
fi
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 TOOL NEW_WORK_DIR [RESULTS_ROOT]" >&2
  echo "       $0 --check [RESULTS_ROOT]" >&2
  exit 2
fi
tool=$(realpath -e -- "$1")
root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
export A14_DATA=$root
unset A13_RUN R21_ARCHIVE
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd "$pub/.."
archive=$root/larch3-A18-B18.gDtsiCTc
mkdir "$out/check"
sha256sum -- "$tool" >"$out/tool.sha256"

# d2 and d6 optimum-count proofs, including supplemental controls
bash "$t/a18_d2.sh" "$tool" "$out/d2" "$root"
python3 -B "$t/a18_d2_report.py" "$out/d2" "$out/check"
bash "$t/a18_marked.sh" "$tool" "$out/capacity"

# d10 unrestricted exclusion, constrained search and enrichment
bash "$t/a18_transfer.sh" "$tool" "$out/transfer" "$root"
bash "$t/a18_conditioned.sh" "$root" "$out/conditioned" "$out/transfer/survivors.tsv"
bash "$t/a18_expand.sh" "$tool" "$out/expansion" "$root"
(cd "$out" && sha256sum --quiet -c "$tables/d10-expand.sha256")
bash "$t/a18_accept.sh" "$tool" "$out/acceptance" "$root"
python3 -B "$t/b18_rectangles.py" "$tool" "$out/rectangles" "$out"
for field in hashes movement updates; do
  cmp "$out/rectangles/b18-$field.tsv" "$tables/b18-$field.tsv"
done

# Founder traces are prerequisites of both the retention replication and final pool.
founder=$archive/founder
if [[ ${A18_DISCOVERY:-0} == 1 ]]; then
  founder=$out/founder
  bash "$t/t18_founders.sh" "$root" "$founder" "$out/check" 2
fi
bash "$t/t18_founders.sh" --check "$founder"
bash "$t/t18_walk.sh" "$root" "$founder" "$out"
if [[ $founder != "$out/founder" ]]; then
  mkdir "$out/founder"
  cp "$founder/parent-history.tsv" "$out/founder/"
fi
bash "$t/a18_pool.sh" "$tool" "$root" "$out"
(cd "$out" && sha256sum --quiet -c "$pub/benchmark-a18-b18.sha256")
echo "A18/B18 and T18 receipts verified"
