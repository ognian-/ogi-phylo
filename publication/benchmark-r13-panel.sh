#!/usr/bin/env bash
# A fixed receiver, two partners, three solo covers and two joint outcomes.
# Price-only panels have no generated rows and never read research labels.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-panel: $*" >&2; exit 1; }
(( $# == 5 )) || die 'usage: benchmark-r13-panel.sh BINARY R12 R7 NEW_DIR d1|d3|d4'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
r=$(realpath -e -- "$2")
v=$(realpath -e -- "$3")
id=$5
case "$id" in
    d1|d3) a=$r/d1feedback
           if [[ $id == d3 ]]; then a=$r/d3continue; fi
           b=$r/portfolio/trials/$id/early/portfolios/run
           c=$r/portfolio/trials/$id/early/control/run;;
    d4) a=$r/d4late; b=$r/d4integrated; c=$v/banks/d4/early/run;;
    *) die 'expected d1, d3, or d4';;
esac
mkdir -- "$4"
out=$(realpath -e -- "$4")
sha256sum -- "$bin" "$here/benchmark-r13-panel.sh" "$a"/{source.pb,proof.txt,discovery.bin} \
    "$b"/{source.pb,proof.txt,discovery.bin} "$c"/{source.pb,proof.txt,discovery.bin} > "$out/inputs.sha256"
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
keys='lower_bound upper_bound prior donor_prior rows columns paid other_paid work verify_work peak_bytes elapsed_ns history_frames history_bytes history_work history_sha256 converged'
printf 'case\tarm\t%s\n' "${keys// /$'\t'}" > "$out/results.tsv"
run() {
    local name=$1 dir=$2 dest=$out/$1
    shift 2
    local -a options=( --fast )
    # The d3 fast AB pilot exhausted its wall cap. Both d3 partner
    # outcomes in the measured panel used ordinary pricing instead.
    if [[ $id == d3 && ( $name == ab || $name == ac ) ]]; then options=(); fi
    local -a cmd=( "$bin" refit "${options[@]}" --history --resume "$dir" "$@" --out "$dest"
        --work 400000000000 --verify-work 120000000000 --memory-mib 4096 --seconds 3600 )
    printf '%q ' PATH=/nonexistent "${cmd[@]}" > "$out/$name.cmd"
    echo >> "$out/$name.cmd"
    PATH=/nonexistent "${cmd[@]}" > "$out/$name.json" 2> "$out/$name.err"
    cmp "$out/$name.json" "$dest/RESULT.json"
    [[ $(fields "$out/$name.json" history_sha256) == $(sha256sum < "$dest/HISTORY.tsv" | cut -d' ' -f1) ]] || die 'changed history'
    printf '%s\t%s\t%s\n' "$id" "$name" "$(fields "$out/$name.json" "$keys")" | tee -a "$out/results.tsv"
}
run a "$a"
run b "$b"
run c "$c"
run ab "$a" --donor "$b" --mode joint --allow-single
run ac "$a" --donor "$c" --mode joint --allow-single
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
