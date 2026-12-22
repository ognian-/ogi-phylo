#!/usr/bin/env bash
# Independent temporal replay with a previously sealed ranking from T20 modes.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
published="$here/../../publication/A20-B20"
if [[ ${1:-} == --check && $# == 2 ]]; then
    cd "$2"
    sha256sum --quiet -c "$published/t20-archive.sha256"
    (cd train && sha256sum --quiet -c lock.sha256)
    (cd held && sha256sum --quiet -c lock.sha256 actions.sha256)
    exit 0
fi
if [[ ${1:-} == --native && $# == 3 ]]; then
    tool=$(realpath -e "$2")
    out=$(realpath -e "$3")
    scratch=$(mktemp -d)
    trap 'rm -rf -- "$scratch"' EXIT
    for input in "$out"/native/*.in; do
        receipt="$scratch/${input##*/}.tsv"
        "$tool" retain-splits "$input" "$receipt"
        cmp "$receipt" "${input%.in}.tsv"
    done
    exit 0
fi
if (( $# != 5 )); then
    echo "usage: $0 TOOL RESULTS_ROOT NEW_WORK_DIR REPORT_DIR FORECAST_TSV|- or --check WORK_DIR or --native TOOL WORK_DIR" >&2
    exit 2
fi
tool=$(realpath -e "$1")
root=$(realpath -e "$2")
out=$(realpath -m "$3")
publish=$(realpath -m "$4")
forecast=$5
if [[ $forecast != - ]]; then forecast=$(realpath -e "$forecast"); fi
mkdir "$out"
mkdir -p "$publish"
python3 -B "$here/t20_menu.py" freeze "$root" "$out"
python3 -B "$here/t20_menu.py" grade "$root" "$out"
python3 -B "$here/t20_acquire.py" "$root" "$out"
python3 -B "$here/t20_controls.py" "$root" "$out" "$publish"
python3 -B "$here/t20_menu.py" freeze "$root" "$out" --held
if [[ $forecast == - ]]; then
    # The joint campaign rebuilds the ranking before any held endpoints exist.
    modes=$(dirname "$out")/modes
    mkdir "$modes"
    bash "$here/t20_modes.sh" train "$root" "$out" "$modes"
    bash "$here/t20_modes.sh" forecast "$root" "$out" "$modes"
    forecast=$modes/forecast.tsv
    cmp "$forecast" "$published/t20-modes-forecast.tsv"
fi
python3 -B "$here/t20_live.py" seal "$tool" "$root" "$out" "$publish" --forecasts "$forecast"
python3 -B "$here/t20_menu.py" grade "$root" "$out" --held
python3 -B "$here/t20_live.py" run "$tool" "$root" "$out" "$publish"
python3 -B "$here/t20_report.py" "$root" "$out" "$publish"
python3 -B "$here/t20_reach.py" "$root" "$out" "$publish"
python3 -B "$here/t20_tail.py" "$tool" "$root" "$out" "$publish"
if [[ $5 == - ]]; then
    bash "$here/t20_modes.sh" grade "$root" "$out" "$modes"
    python3 -B "$here/t20_modes_follow.py" "$out" "$modes"
fi
cp "$out/held/lock.sha256" "$publish/t20-menu.sha256"
cp "$out/held/actions.sha256" "$publish/t20-actions.sha256"
cp "$out/held/work.tsv" "$publish/t20-quotes.tsv"
cp "$out/held/reservations.tsv" "$publish/t20-reservations.tsv"
cp "$out/acquisition.tsv" "$publish/t20-acquisition.tsv"
(
    cd "$out"
    sha256sum protocol.txt train/{method.txt,lock.sha256} held/{method.txt,policy.txt,lock.sha256,actions.sha256}
    find . -type f \( -name '*.tsv' -o -name '*.pb' -o -name '*.in' \) -print0 |
        sort -z | xargs -0 sha256sum
) > "$publish/t20-archive.sha256"
