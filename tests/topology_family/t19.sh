#!/usr/bin/env bash
# Full intervention replay, archive validation or native-only control.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
published="$here/../../publication/A19-B19"
if [[ ${1:-} == --check && $# == 2 ]]; then
    cd "$2"
    sha256sum --quiet -c "$published/t19-archive.sha256"
    sha256sum --quiet -c forecast.sha256
    exit 0
fi
if [[ ${1:-} == --native && $# == 3 ]]; then
    tool=$(realpath -e "$2")
    out=$(realpath -e "$3")
    scratch=$(mktemp -d)
    trap 'rm -rf -- "$scratch"' EXIT
    python3 -B "$here/t19_native.py" --quick "$tool"
    for input in "$out"/{native,ledger}/*.in; do
        if [[ ${input##*/} == malformed.in ]]; then continue; fi
        receipt="$scratch/${input##*/}.tsv"
        "$tool" retain-splits "$input" "$receipt"
        cmp "$receipt" "${input%.in}.tsv"
    done
    exit 0
fi
if (( $# != 4 )); then
    echo "usage: $0 TOOL RESULTS_ROOT NEW_WORK_DIR REPORT_DIR or --check WORK_DIR or --native TOOL WORK_DIR" >&2
    exit 2
fi
tool=$(realpath -e "$1")
root=$(realpath -e "$2")
out=$(realpath -m "$3")
publish=$(realpath -m "$4")
mkdir "$out"
mkdir -p "$publish"
python3 -B "$here/t19_native.py" "$tool" "$root" "$out/native" "$publish"
python3 -B "$here/t19_acquire.py" "$root" "$out"
python3 -B "$here/t19_founders.py" freeze "$root" "$out" "$publish"
python3 -B "$here/t19_streams.py" "$root" "$out" "$publish"
python3 -B "$here/t19_founders.py" grade "$root" "$out" "$publish"
python3 -B "$here/t19_motif_sites.py" "$root" "$out" "$publish"
python3 -B "$here/t19_replan.py" "$tool" "$root" "$out" "$publish"
python3 -B "$here/t19_continue.py" "$root" "$out" "$publish"
python3 -B "$here/t19_verify.py" "$root" "$out" "$publish"
python3 -B "$here/t19_projection.py" "$root" "$out" "$publish"
python3 -B "$here/t19_signals.py" "$root" "$out" "$publish"
python3 -B "$here/t19_bills.py" "$out" "$publish"
cp "$out/forecast.sha256" "$publish/t19-forecast.sha256"
cp "$out/acquisition.tsv" "$publish/t19-acquisition.tsv"
(
    cd "$out"
    sha256sum forecast.sha256 protocol.txt method.txt streams.txt
    find . -type f \( -name '*.tsv' -o -name '*.pb' -o -name '*.in' \) -print0 |
        sort -z | xargs -0 sha256sum
) > "$publish/t19-archive.sha256"
