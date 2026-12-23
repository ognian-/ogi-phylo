#!/usr/bin/env bash
# Fresh early founders, ordered tie interventions and exact delayed packets.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables="$here/../../publication/A24-B24"
if [[ ${1:-} == --check && $# == 2 ]]; then
    out=$(realpath -e -- "$2")
    cd -- "$out"
    sha256sum --quiet -c "$tables/t24-archive.sha256" archive.sha256 prefix.sha256 transfer-lock.sha256
    for folder in fresh-{0..9}; do
        (cd -- "$folder" && sha256sum --quiet -c locks.sha256)
    done
    cd -- "$here"
    sha256sum --quiet -c "$tables/t24-driver.sha256" "$out/seal.sha256" \
        "$out/transfer-spec.sha256" "$out/transfer-script.sha256"
    exit 0
fi
if [[ ${1:-} == --native && $# == 3 ]]; then
    python3 -B "$here/t24_replay.py" "$2" "$3"
    exit 0
fi
if [[ ${1:-} == --marker && $# == 3 ]]; then
    python3 -B "$here/t24_marker.py" --native "$2" "$3"
    exit 0
fi
if (( $# != 3 )); then
    echo "usage: $0 RESULTS_ROOT NEW_WORK_DIR REPORT_DIR" >&2
    echo "       $0 --check WORK_DIR | --native TOOL WORK_DIR | --marker TOOL WORK_DIR" >&2
    exit 2
fi
root=$(realpath -e -- "$1")
out=$(realpath -m -- "$2")
publish=$(realpath -m -- "$3")
mkdir "$out"
mkdir -p "$publish"
python3 -B "$here/t24_acquire.py" "$root" "$out" --workers "${T24_WORKERS:-2}"
python3 -B "$here/t24_live.py" "$root" "$out" --workers "${T24_WORKERS:-2}"
python3 -B "$here/t24_report.py" "$root" "$out" "$publish"
python3 -B "$here/t24_transfer.py" "$out"
python3 -B "$here/t24_retry.py" "$out" "$publish"
python3 -B "$here/t24_marker.py" "$root" "$out" "$publish"
python3 -B "$here/t24_marker.py" --native "$root/larch3-A23-B23.7YViPMG3/integration/larch3" "$out"
python3 -B "$here/t24_tiny.py"
(
    cd -- "$here"
    sha256sum t24.sh t24_*.py t24_*.txt
) > "$publish/t24-driver.sha256"
(
    cd -- "$out"
    cut -f1-10 lineages.tsv > "$publish/t24-acquisition.tsv"
    cp transfer-weights.tsv "$publish/t24-transfer-weights.tsv"
    (
        find . -type f \( -name '*.tsv' -o -name '*.pb' -o -name '*.in' \) -print0 |
            sort -z | xargs -0 sha256sum
    ) > archive.sha256
    sha256sum founders.txt seal.sha256 prefix.sha256 archive.sha256 fresh-{0..9}/locks.sha256 \
        transfer-spec.sha256 transfer-script.sha256 transfer-lock.sha256
) > "$publish/t24-archive.sha256"
