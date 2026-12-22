#!/usr/bin/env bash
# Full research campaign. Refit numerical proposals only when requested.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
umask 077
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A19-B19
t=$pub/../tests/topology_family
if [[ ${1:-} == --check && $# -le 2 ]]; then
  root=$(realpath -e -- "${2:-$pub/../../ogi-phylo-results}")
  cd "$root/larch3-A19-B19.eMcgLgLA"
  sha256sum --quiet -c "$pub/benchmark-a19-b19.sha256" "$tables/d10-enrich.sha256" "$tables/d10-binary.sha256"
  for item in chai:chai chai:chai-orders tight/full:tight-predictions d6/probes/run:d6-probes d6:d6-marked \
              d2:d2-ledgers repacking:d10-repack; do
    (cd "${item%:*}" && sha256sum --quiet -c "$tables/${item#*:}.sha256")
  done
  bash "$t/t19.sh" --check "$PWD/temporal"
  echo "A19, B19 and T19 archive checks passed"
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
mkdir "$out/check"
sha256sum -- "$tool" >"$out/tool.sha256"

# Verify both public starts on all ten alignments. Keep tree and LB separate.
python3 -B "$t/a19_scores.py" "$tool" "$out/scores" "$root"
cmp "$out/scores/scores.tsv" "$tables/scores.tsv"
bash "$t/a19_chai.sh" "$tool" "$root/larch3-A19-scope.heWTVg5s" "$out/chai"
bash "$t/a19_chai_order.sh" "$tool" "$root/larch3-A19-scope.heWTVg5s" "$out/chai"
bash "$t/a19_tight.sh" "$tool" "$out/tight" "$root"
(cd "$out/tight" && sha256sum --quiet -c "$tables/tight-predictions.sha256")

# Signed clade domains, exact arithmetic rechecks and two intersected searches.
bash "$t/a19_pressure.sh" "$tool" "$out/pressure" "$root"
bash "$t/a19_repack.sh" "$out/repacking" "$root"
python3 -B "$t/a19_pressure.py" "$out/pressure" "$out/repacking"
bash "$t/a19_binary.sh" "$root" "$out"

# d2 and d6 optimum-count proofs and lazy probes.
bash "$t/a19_d2.sh" "$tool" "$out/d2" "$root"
python3 -B "$t/a19_d2_report.py" "$out/d2" "$out/check"
bash "$t/a19_marked.sh" "$tool" "$out/d6"
bash "$t/a19_probes.sh" "$tool" "$out/probes"

# Three new joint menus, independent counts and context changes.
bash "$t/a19_enrich.sh" "$tool" "$out/enrichment" "$root"
(cd "$out" && sha256sum --quiet -c "$tables/d10-enrich.sha256")
bash "$t/b19_context.sh" "$tool" "$out/context" "$root" "$out/enrichment"

# Histories are frozen before labels are read.
bash "$t/t19.sh" "$tool" "$root" "$out/temporal" "$out/check"
bash "$t/t19.sh" --native "$tool" "$out/temporal"
echo "Verified A19/B19 and T19 in $out"
