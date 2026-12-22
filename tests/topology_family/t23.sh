#!/usr/bin/env bash
# Prospective T23 founder acquisition, continuation, direct replication and audit.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables="$here/../../publication/A23-B23"
if [[ ${1:-} == --check && $# == 2 ]]; then
    out=$(realpath -e -- "$2")
    cd -- "$out"
    sha256sum --quiet -c "$tables/t23-archive.sha256" archive.sha256
    tail -n 1 seal.sha256 | sha256sum --quiet -c -
    (cd replication && sha256sum --quiet -c seal.sha256 archive.sha256)
    cd -- "$here"
    sha256sum --quiet -c "$tables/t23-driver.sha256" "$out/controls.sha256"
    head -n -1 "$out/seal.sha256" | sha256sum --quiet -c -
    tail -n +4 "$out/replication.txt" | sha256sum --quiet -c -
    exit 0
fi
if [[ ${1:-} == --native && $# == 3 ]]; then
    python3 -B "$here/t23_replay.py" "$2" "$3"
    python3 -B "$here/t23_rescue.py" --native "$2" "$3"
    exit 0
fi
if (( $# != 3 )); then
    echo "usage: $0 RESULTS_ROOT NEW_WORK_DIR REPORT_DIR" >&2
    echo "       $0 --check WORK_DIR | --native TOOL WORK_DIR" >&2
    exit 2
fi
root=$(realpath -e -- "$1")
out=$(realpath -m -- "$2")
publish=$(realpath -m -- "$3")
mkdir "$out"
mkdir -p "$publish"
python3 -B "$here/t23_acquire.py" "$root" "$out" --workers "${T23_WORKERS:-2}"
python3 -B "$here/t23_live.py" "$root" "$out" --workers "${T23_WORKERS:-2}"
(cd -- "$here" && sha256sum t23_controls.txt) > "$out/controls.sha256"
python3 -B "$here/t23_replication.py" "$root" "$out" --workers "${T23_WORKERS:-2}"
python3 -B "$here/t23_report.py" "$root" "$out" "$publish"
python3 -B "$here/t23_rescue.py" "$root" "$out" "$publish"
python3 -B "$here/t23_subsets.py" "$root" "$out" "$publish"
(
    cd -- "$here"
    sha256sum t23.sh t23_*.py t23_*.txt
) > "$publish/t23-driver.sha256"
(
    cd -- "$out"
    cut -f1-10 lineages.tsv > "$publish/t23-acquisition.tsv"
    cut -f1-10 replication/lineages.tsv > "$publish/t23-replication.tsv"
    for folder in . replication; do
        (
            cd -- "$folder"
            find . -path ./replication -prune -o -type f \
                \( -name '*.tsv' -o -name '*.pb' -o -name '*.in' \) -print0 |
                sort -z | xargs -0 sha256sum
        ) > "$folder/archive.sha256"
    done
    sha256sum founders.txt seal.sha256 controls.sha256 replication.txt replication/seal.sha256 \
        archive.sha256 replication/archive.sha256
) > "$publish/t23-archive.sha256"
