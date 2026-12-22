#!/usr/bin/env bash
# Full research replay. The large construction and the independent GMP-based
# checks run sequentially to limit peak memory and host contention.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
pub=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$pub/A17-B17
t=$pub/../tests/topology_family
tool=$(realpath -e -- "$1")
root=$(realpath -e -- "${3:-$pub/../../ogi-phylo-results}")
export A14_DATA=$root
export A13_RUN=$root/larch3-A13-B13.Qmik1IPg/run
export R21_ARCHIVE=$root/larch3-r21.e5SIe8JE
mkdir -- "$2"
out=$(realpath -e -- "$2")
cd "$pub/.."
historical=$root/larch3-A16-B16.MlbTX4vQ
archive=$root/larch3-A17-B17.qrfvZtIE
mkdir "$out/check"
sha256sum -- "$tool" >"$out/tool.sha256"

# d2 count and d6 upper, with independent calculators
bash "$t/a17_d2.sh" "$tool" "$out/d2-fixed" "$root"
python3 -B "$t/a17_d2_report.py" "$out/d2-fixed" "$out/check"
python3 -B "$t/a17_d2_spectrum.py" "$root" "$out/d2-fixed" "$out/check"
for f in d2-{cover,upper,exteriors,requirements,charts,lower,cross,spectrum,spectrum-sites}.tsv; do
  cmp "$out/check/$f" "$tables/$f"
done
bash "$t/a17_marked.sh" "$tool" "$out/capacity"
bash "$t/a17_stems.sh" "$tool" "$out/stems"
for arm in pilot joint; do
  python3 -B "$t/a17_marked_$arm.py" "$out/capacity" "$out/check" --data "$root"
  cmp "$out/check/d6-capacity-$arm.tsv" "$tables/d6-capacity-$arm.tsv"
done
for mode in palette reroot; do
  for f in exact-bounds exact-marks; do
    cmp "$out/capacity/$mode/$f.tsv" "$out/stems/$mode/$f.tsv"
  done
done

# d10 exclusion, finite grammar growth, whole-context and display checks
bash "$t/a17_transfer.sh" "$tool" "$out/transfer" "$root"
bash "$t/a17_transfer_negative.sh" "$tool" "$out/transfer" "$root"
bash "$t/a17_expand.sh" "$tool" "$out/expansion" "$root"
bash "$t/a17_accept.sh" "$tool" "$root" "$out/expansion" "$out/acceptance"
bash "$t/a17_expand_joint.sh" "$out/expansion" "$out/acceptance/joint-result"
(cd "$out"; sha256sum --quiet -c "$tables/d10-expand.sha256" "$tables/d10-expand-joint.sha256")
python3 -B "$t/b17_rectangles.py" "$tool" "$out/rectangles" "$historical"

# Historical acquisition is expensive. Check the exact archived observations
# unless a fresh acquisition is requested.
if [[ ${A17_DISCOVERY:-0} == 1 ]]; then
  founder=$out/founder
  validation=$out/validation
  bash "$t/t17_founders.sh" "$root" "$founder" "$out/check" 3
  cmp "$out/check/t17-founders-two-ended-paths.tsv" "$tables/t17-founders-two-ended-paths.tsv"
  python3 -B "$t/t17_memory_acquire.py" "$root" "$validation"
else
  founder=$archive/founder
  validation=$archive/memory
fi
python3 -B "$t/t17_founder_seal.py" "$founder" --check
(cd "$founder"; sha256sum --quiet -c "$tables/t17-founders.sha256")
bash "$t/t17_retention.sh" "$root" "$founder" "$validation" "$out"
bash "$t/t17_founder_transfer.sh" "$root" "$validation" "$out/transfer-test" "$out/check"
for f in t17-founders-transfer.sha256 t17-founders-transfer-predictions.tsv; do
  cmp "$out/check/$f" "$tables/$f"
done
python3 -B "$t/a17_conditioned.py" "$root" "$founder" "$out/conditioned"
python3 -B "$t/a17_preserve.py" "$root" "$founder" "$out/conditioned" "$out/protected"
(cd "$out"; sha256sum --quiet -c "$pub/benchmark-a17-b17.sha256")
echo "A17/B17 and T17 panels verified"
