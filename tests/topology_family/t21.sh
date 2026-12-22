#!/usr/bin/env bash
# A21/T21 prospective grammar intervention. Keep acquisition and evaluation serial.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables="$here/../../publication/A21-B21"
if [[ ${1:-} == --check && $# == 2 ]]; then
    (cd -- "$here" && sha256sum --quiet -c "$tables/t21-driver.sha256")
    cd -- "$2"
    sha256sum --quiet -c "$tables/t21-archive.sha256" lock.sha256
    (cd transfer && sha256sum --quiet -c lock.sha256)
    exit 0
fi
if [[ ${1:-} == --native && $# == 3 ]]; then
    tool=$(realpath -e -- "$2")
    out=$(realpath -e -- "$3")
    scratch=$(mktemp -d)
    trap 'rm -rf -- "$scratch"' EXIT
    for input in "$out"/{,transfer/}native/*.in; do
        "$tool" retain-splits "$input" "$scratch/receipt.tsv"
        cmp "$scratch/receipt.tsv" "${input%.in}.tsv"
        rm -- "$scratch/receipt.tsv"
    done
    python3 -B "$here/t21_replay.py" "$tool" "$out"
    exit 0
fi
if (( $# < 3 || $# > 4 )); then
    echo "usage: $0 RESULTS_ROOT NEW_WORK_DIR REPORT_DIR [B21_ENRICHMENT_DIR]" >&2
    echo "       $0 --check WORK_DIR | --native TOOL WORK_DIR" >&2
    exit 2
fi
root=$(realpath -e -- "$1")
out=$(realpath -m -- "$2")
publish=$(realpath -m -- "$3")
external=$(realpath -e -- "${4:-$root/larch3-A21-B21.zMYXFzug/enrichment}")
tool="$root/larch3-A20-B20.Y4qyDlQF/integration/larch3"
mkdir "$out"
mkdir -p "$publish"
python3 -B "$here/t21_acquire.py" "$root" "$tool" "$out"
python3 -B "$here/t21_menu.py" "$root" "$tool" "$out"
python3 -B "$here/t21_menu.py" "$root" "$tool" "$out/transfer" --external "$external"
python3 -B "$here/t21_live.py" "$root" "$tool" "$out"
python3 -B "$here/t21_live.py" "$root" "$tool" "$out/transfer"
python3 -B "$here/t21_report.py" "$out" "$publish"
cp "$out/lock.sha256" "$publish/t21-menu.sha256"
cp "$out/transfer/lock.sha256" "$publish/t21-transfer.sha256"
cp "$out/cost.tsv" "$publish/t21-quote-cost.tsv"
cut -f1-10 "$out/lineages.tsv" >"$publish/t21-acquisition.tsv"
cut -f1-6 "$out/reserve.tsv" >"$publish/t21-reserve.tsv"
(cd -- "$here" && sha256sum t21.sh t21_protocol.txt t21_{acquire,menu,live,report,replay}.py) > "$publish/t21-driver.sha256"
(
    cd -- "$out"
    sha256sum protocol.txt {,transfer/}{lock.sha256,schedule.txt,spec.txt,execution.txt}
    find . -type f \( -name '*.tsv' -o -name '*.pb' -o -name '*.in' \) -print0 |
        sort -z | xargs -0 sha256sum
) > "$publish/t21-archive.sha256"
