#!/usr/bin/env bash
# Supplementary d10 signed probes. Keep all receipts independent of the primary trial.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
here=$(cd "$(dirname "$0")" && pwd)
py=${PYTHON:-python3}
data=$(realpath "${2:?--check or --fit RESULTS_ROOT DEST}")
out=$(realpath -m "${3:?output directory}")
archive=$data/larch3-A27-B27.vrbzyRru/modes/follow
pub=$here/../../publication/A27-B27
mkdir -p "$out"
pins() {
    (cd "$out" && sha256sum history.tsv prior.tsv seed-prices.tsv base.tsv base-excluded.tsv \
        branch-{prices,results}.tsv point-{264,1970}.txt {trigger,union}-{cuts,points,prices,branches,results}.tsv \
        {direct,trigger,union}-excluded.tsv excluded.tsv d10-modes-follow.tsv \
        d10-modes-follow-{sites,supports,vectors,trigger,union}.tsv >follow.sha256)
}
if [[ $1 == pins ]]; then pins; exit 0; fi
[[ "$out" != "$archive" ]] || { echo "Use a fresh scratch directory" >&2; exit 1; }
args=()
case "$1" in
    --check)
        cp "$archive"/{base.tsv,branch-prices.tsv,point-{264,1970}.txt,{trigger,union}-{cuts,points,prices,branches}.tsv} "$out/"
        ;;
    --fit) args+=(--fit) ;;
    *) exit 2 ;;
esac
"$py" -B "$here/a27_modes_follow.py" "$out" "$data" "${args[@]}"
pins
cmp "$out/follow.sha256" "$pub/d10-modes-follow.sha256"
for file in "$out"/d10-modes-follow*.tsv; do
    cmp "$file" "$pub/$(basename "$file")"
done
