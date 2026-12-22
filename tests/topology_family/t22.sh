#!/usr/bin/env bash
# Prospective recycling continuation on the fixed T21 d10 donor histories.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables="$here/../../publication/A22-B22"
if [[ ${1:-} == --check && $# == 2 ]]; then
    cd -- "$2"
    sha256sum --quiet -c "$tables/t22-archive.sha256"
    files="$PWD/acquisition.sha256"
    (cd -- "$here" && sha256sum --quiet -c "$files" "$tables/t22-driver.sha256")
    for folder in t{2,8}-{0..5}; do (cd -- "$folder" && sha256sum --quiet -c archive.sha256); done
    exit 0
fi
if [[ ${1:-} == --native && $# == 3 ]]; then
    python3 -B "$here/t22_replay.py" "$2" "$3"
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
python3 -B "$here/t22_live.py" "$root" "$out" --workers "${T22_WORKERS:-2}"
python3 -B "$here/t22_report.py" "$root" "$out" "$publish"
(
    cd -- "$here"
    sha256sum t22.sh t22_{audit,live,replay,report}.py t22_protocol.txt t22_pins.sha256
) > "$publish/t22-driver.sha256"
(
    cd -- "$out"
    for folder in t{2,8}-{0..5}; do
        (
            cd -- "$folder"
            find . -type f \( -name '*.tsv' -o -name '*.pb' -o -name '*.in' \) -print0 |
                sort -z | xargs -0 sha256sum
        ) > "$folder/archive.sha256"
    done
    sha256sum acquisition.sha256 t{2,8}-{0..5}/archive.sha256
) > "$publish/t22-archive.sha256"
