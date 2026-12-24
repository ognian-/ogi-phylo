#!/usr/bin/env bash
# Exhaustive S31 alignment and named-tree census. Python standard library only.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE
mode=generate
if [[ ${1:-} == --check ]]; then
    mode=check
    shift
fi
[[ $# == 2 ]] || { echo "usage: $0 [--check] OUTDIR RESULTS_ROOT" >&2; exit 2; }
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A31-B31
python=${PYTHON:-python3}
dest=$(realpath -m -- "$1")
# Self-contained inputs. Keep the common campaign interface and validate
# the results root, without consulting historical or live solver outputs.
[[ -d $2 ]]
if [[ $mode == generate ]]; then
    mkdir -p -- "$dest"
    [[ -z $(find "$dest" -mindepth 1 -maxdepth 1 -print -quit) ]] ||
        { echo "expected an empty output directory" >&2; exit 2; }
    cp -- "$t/s31_census.txt" "$dest/protocol.txt"
    (cd "$dest" && sha256sum protocol.txt > protocol.sha256)
    "$python" -B "$t/s31_census.py" "$dest" > "$dest/census.log"
    "$python" -B "$t/s31_census_walk.py" "$dest" > "$dest/walk.log"
    "$python" -B "$t/s31_min_guard.py" "$dest" --discover > "$dest/guard.log"
    "$python" -B "$t/s31_min.py" "$dest" > "$dest/min.log"
    "$python" -B "$t/s31_census_verify.py" "$dest" > "$dest/verify.log"
    "$python" -B "$t/s31_census_path_check.py" "$dest" > "$dest/path.log"
fi
(cd "$dest" && sha256sum --quiet -c "$tables/s31-census-receipts.sha256" &&
    sha256sum --quiet -c protocol.sha256)
cmp -- "$dest/protocol.txt" "$t/s31_census.txt"
for file in "$tables"/s31-census-*.tsv "$tables"/s31-census-*.json "$tables"/s31-min-*.tsv; do
    cmp -- "$file" "$dest/${file##*/}"
done
if [[ $mode == check ]]; then
    for part in s31_min_guard s31_min s31_census_verify s31_census_path_check; do
        "$python" -B "$t/$part.py" "$dest" --check
    done
fi
echo "S31 alignment census, guarded minima, path families and walk inputs verified"
