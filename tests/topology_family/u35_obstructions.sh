#!/usr/bin/env bash
# Full small census requires only this checkout, Python with NumPy and C++20.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
unset PYTHONOPTIMIZE U34_CATALOG U34_ROWS
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A35-B35
python=${PYTHON:-python3}
mode=run
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
[[ $# == 1 ]] || { echo "usage: $0 [--check|--audit] OBSTRUCTIONS_DIR" >&2; exit 2; }
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
job=$(realpath -m -- "$1")
if [[ $mode == audit ]]; then job=$tmp/obstructions; fi
if [[ $mode != check ]]; then
    mkdir -- "$job"
    cp "$t/u35_obstructions.txt" "$job/registered.txt"
    (cd "$job" && sha256sum registered.txt >protocol.sha256)
    "$python" -B "$t/u35_core.py" "$tmp"
    "${CXX:-g++}" -std=c++20 -O3 -march=native -I"$tmp" "$t/u35_census.cpp" -o "$job/batch"
    "$python" -B "$t/u35_census.py" "$job" >"$job/census.log"
    "$python" -B "$t/u35_temporal.py" "$job"
    "$python" -B "$t/u35_time_box.py" "$job" >"$job/box.log"
    "$python" -B "$t/u35_barrier.py" "$job" >"$job/barrier.log"
    "${CXX:-g++}" -std=c++20 -O3 -I"$tmp" "$t/u35_native.cpp" -o "$tmp/solver"
    "$python" -B "$t/u35_examples.py" --archive "$job" "$tmp" "$job" >"$job/example.log"
else
    "$python" -B "$t/u35_examples.py" >"$tmp/examples.log"
fi
cmp "$job/registered.txt" "$t/u35_obstructions.txt"
(cd "$job" && sha256sum --quiet -c protocol.sha256)
for k in census first time-example time-census time-history time-box replay deletions spr spr-examples spr-replay; do
    cmp "$job/u35-$k.tsv" "$tables/u35-$k.tsv"
done
echo 'U35 small walk obstructions checked'
