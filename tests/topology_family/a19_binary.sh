#!/usr/bin/env bash
# Requires the independently replayed repacking and three disjunction waves.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
data=$(realpath -e -- "$1")
out=$(realpath -e -- "$2")
archive=$data/larch3-A19-B19.eMcgLgLA
run=("$here/a19_binary.py" "$out/repacking" --data "$data")
for wave in 1 2 3; do
  python3 -B "${run[@]}" --recount --wave "$wave"
done
for dir in binary intersection; do
  args=("$out/$dir")
  if [[ $dir == intersection ]]; then args+=(--wave 3 --meet "$out/binary" --budget 0); fi
  if [[ ${A19_REFIT:-0} == 1 ]]; then
    "${A19_FIT_PYTHON:-python3}" -B "${run[@]}" "${args[@]}"
  else
    mkdir "$out/$dir"
    cp -- "$archive/$dir"/{nodes,binary}.tsv "$out/$dir/"
  fi
  python3 -B "${run[@]}" "${args[@]}" --verify
done
for dir in follow preserve; do
  script=$here/a19_preserve.py
  if [[ $dir == follow ]]; then script=$here/a19_product_queue.py; fi
  if [[ ${A19_REFIT:-0} == 1 ]]; then
    "${A19_FIT_PYTHON:-python3}" -B "$script" "$out" --data "$data"
  else
    mkdir "$out/$dir"
    cp -- "$archive/$dir"/{leaves,trials}-*.tsv "$out/$dir/"
  fi
  python3 -B "$script" "$out" --data "$data" --verify
done
(cd "$out" && sha256sum --quiet -c "$here/../../publication/A19-B19/d10-binary.sha256")
