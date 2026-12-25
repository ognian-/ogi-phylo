#!/usr/bin/env bash
# Independent paid walks and retrospective reduction of earlier failures.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
unset PYTHONOPTIMIZE U34_CATALOG U34_ROWS
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A35-B35
mode=run
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
[[ $# == 2 ]] || { echo "usage: $0 [--check|--audit] UNIFIED_DIR RESULTS_ROOT" >&2; exit 2; }
python=${PYTHON:-python3}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
job=$(realpath -m -- "$1")
root=$(realpath -e -- "$2")
if [[ $mode == audit ]]; then job=$tmp/unified; fi
if [[ $mode != check ]]; then
    mkdir -- "$job"
    cp "$t/u35_protocol.txt" "$job/registered.txt"
    (cd "$job" && sha256sum registered.txt >protocol.sha256)
    "$python" -B "$t/u35_inputs.py" "$root" "$job"
    "$python" -B "$t/u35_steer.py" "$job" "$job"
    (cd "$job" && sha256sum u35-prices.tsv u35-steering.tsv u35-projections.tsv >queues.sha256)
    "$python" -B "$t/u35_price.py" "$root" "$job" "$job" >"$job/price.log"
    build=("${CXX:-g++}" -std=c++20 -O3 -march=native)
    sed 's/n > 11/n > 12/' "$t/u31_centroid.cpp" >"$job/centroid.cpp"
    "${build[@]}" "$job/centroid.cpp" -o "$job/centroid"
    (cd "$t"; "$python" -B -c 'from u31_oracle import controls; import sys; controls(*sys.argv[1:])' \
        "$job/centroid" "$root/larch3-A32-B32.KvjqtxmH/unified/literal") >"$job/controls.log"
    "${build[@]}" "$t/u34_native.cpp" -o "$job/native"
    "${build[@]}" -DU34_PROJECT "$t/u34_native.cpp" -o "$job/project"
    "$python" -B "$t/u35_core.py" "$job"
    "${build[@]}" -Wall -Wextra -Werror -I"$job" "$t/u35_native.cpp" -o "$job/solver"
    "${build[@]}" -Wall -Wextra -Werror -I"$job" "$t/u35_ports.cpp" -o "$job/ports"
    (cd "$job"
     "$python" -B -c 'from resource import getrusage,RUSAGE_CHILDREN
import subprocess,pathlib
subprocess.run(["./project","--catalogue","prices.bin"],check=True)
pathlib.Path("catalogue.rss").write_text(str(getrusage(RUSAGE_CHILDREN).ru_maxrss)+"\n")' \
        >catalogue.log 2>catalogue.bill
     sha256sum prices.bin >prices.sha256)
    "$python" -B "$t/u35_ports.py" "$job" "$job"
    "$python" -B "$t/u35_ninth.py" "$job" "$job" >"$job/ninth.log"
    for group in real donor random; do
        "$python" -B "$t/u35_walk.py" "$job" "$group" >"$job/walk-$group.log"
        "$python" -B "$t/u31_oracle.py" "$job/centroid" "$job/$group" >"$job/oracle-$group.log"
        "$python" -B "$t/u35_check.py" "$root" "$job" "$group" >"$job/check-$group.log"
    done
    "$python" -B "$t/u35_report.py" "$job" "$job"
    "$python" -B "$t/u35_filter.py" "$job" "$job" >"$job/filter.log"
    "$python" -B "$t/u35_filter_controls.py" "$job" "$job" >"$job/filter-controls.log"
    "$python" -B "$t/u35_reduce.py" "$root" "$job" >"$job/reduce.log"
    "$python" -B "$t/u35_stall.py" "$root" "$job" >"$job/stall.log"
    "$python" -B "$t/u35_band.py" "$root" "$job"
    "$python" -B "$t/u35_routes.py" "$root" "$job" "$job" --replay >"$job/routes.log"
    "$python" -B "$t/u35_escape.py" "$root" "$job" "$job" --audit >"$job/escape.log"
    "$python" -B "$t/u35_validate.py" "$root" "$job" "$job"
    "$python" -B "$t/u33_example.py" --all --edits >"$job/earlier.log"
else
    "$python" -B "$t/u35_report.py" "$job" "$tmp"
    "$python" -B "$t/u35_steer.py" "$job" "$tmp" >"$tmp/steer.log"
    "$python" -B "$t/u35_routes.py" "$root" "$job" "$tmp" >"$tmp/routes.log"
    "$python" -B "$t/u35_validate.py" "$root" "$job" "$tmp"
    for file in "$tmp"/u35-*.tsv; do
        [[ $file == */u35-steering-time.tsv ]] && continue
        cmp "$file" "$job/${file##*/}"
    done
fi
cmp "$job/registered.txt" "$t/u35_protocol.txt"
(cd "$job" && sha256sum --quiet -c "$tables/u35-receipts.sha256" prices.sha256 queues.sha256)
for file in "$job"/u35-*.tsv; do
    case $file in
        */u35-prices.tsv|*/u35-intervention-path.tsv) continue ;;
        */u35-time.tsv|*/u35-*-time.tsv) if [[ $mode != check ]]; then continue; fi ;;
    esac
    cmp "$file" "$tables/${file##*/}"
done
echo 'U35 transactions, steering, diagnostics and reductions checked'
