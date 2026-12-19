#!/usr/bin/env bash
# R21 measures just d10. Preserve the frozen R20 trials and their collection
# format. A ten-case suite is incomplete even if this one pair qualifies.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=benchmark-r21-d10-gate
runner=$here/benchmark-r20-release.sh
base=(benchmark-r20-release.{sh,awk,tsv} R20-{budgets,public}.tsv benchmark-r16-release-time.c
      benchmark-r18-release-stages.sh benchmark-r18-release-crossings.awk benchmark-r16-stages.sh
      bench-json.awk benchmark-r20-release-banks.pl)
files=("${base[@]}" "$tool".{sh,awk})
die() { echo "$tool: $*" >&2; exit 1; }
usage() { die 'usage: serial|freeze BIN NEW_ROOT | run|finish BIN cold|repeat ROOT | collect BIN ROOT NEW_REPORT'; }
digest() { sha256sum <"$1" | cut -d' ' -f1; }
(( $# >= 3 )) || usage
op=$1
bin=$(realpath -e -- "$2")
[[ -f $bin && -x $bin ]] || die 'need an installed executable'
sha=$(digest "$bin")
# Hash the ordered list, including names. The R20 runner also verifies
# individual founder, budget, default, timer and reader pins.
pin=079a8c338c58d74fcd2af3c24780a6a49cf5ef8a5184bb95fd282d30170d55ac
[[ $(cd "$here" && sha256sum "${base[@]}" | sha256sum | cut -d' ' -f1) == "$pin" ]] ||
    die 'R20 qualification tools or inputs differ'

freeze() {
    mkdir -- "$1"
    root=$(realpath -e -- "$1")
    mkdir "$root"/{program,cold,repeat}
    (cd "$here" && cp -- "${files[@]}" "$root/program/")
    (cd "$root" && sha256sum program/* "$bin" >inputs.sha256)
}
check_freeze() {
    (cd "$root" && sha256sum program/* "$bin" | cmp - inputs.sha256) ||
        die 'installed binary or qualification tools changed'
    local file
    for file in "${files[@]}"; do cmp -- "$here/$file" "$root/program/$file"; done
}
collect() {
    local report panel dir status
    local -a trials=("$root"/{cold,repeat}/d10)
    # Historical R20 archives already seal the tools inside each trial.
    if [[ -e $root/inputs.sha256 ]]; then check_freeze; fi
    for panel in cold repeat; do
        dir=$root/$panel/d10
        [[ $(cut -f1,3,4 "$dir/launch.tsv") == $'d10\tpublic\t'"$panel" &&
           $(cut -f3 "$dir/request.tsv") == "$sha" ]] || die "wrong $panel trial or binary"
    done
    mkdir -- "$1"
    report=$(realpath -e -- "$1")
    "$runner" collect public "$report/r20" "${trials[@]}" >"$report/collection.log"
    "$here/benchmark-r20-release-banks.pl" "${trials[@]}" >"$report/banks.tsv"
    # Check each independently timed native replay once more with the
    # supplied executable. Keep the new output out of the sealed trials.
    for panel in cold repeat; do
        dir=$root/$panel/d10
        status=$(tail -n1 "$dir/run.tsv" | cut -f15)
        if [[ $status == bounded || $status == optimal ]]; then
            env -i PATH=/nonexistent LC_ALL=C "$bin" verify --solution "$dir/solution" \
                --seconds 1200 --memory-mib 8192 --verify-work 120000000000 \
                >"$report/$panel.json" 2>"$report/$panel.err"
            cmp -- "$report/$panel.json" "$dir/replay.json"
        fi
    done
    [[ $(digest "$bin") == "$sha" ]] || die 'binary changed during collection'
    cp -- "$here/$tool".{sh,awk} "$here/benchmark-r20-release-banks.pl" "$report/"
    (
        cd "$report"
        awk -v binary="$sha" -f "$tool.awk" r20/{launches,runs,stages,gates}.tsv >summary.tsv
        sha256sum ./*.{sh,awk,pl,tsv,log} r20/SHA256SUMS >SHA256SUMS
        for panel in cold repeat; do
            if [[ -f $panel.json ]]; then sha256sum "$panel".{json,err} >>SHA256SUMS; fi
        done
        cat summary.tsv
        if [[ $(tail -n1 summary.tsv | cut -f1) != PASS ]]; then exit 3; fi
    )
}
case "$op" in
    serial|freeze)
        (( $# == 3 )) || usage
        freeze "$3"
        if [[ $op == serial ]]; then
            frozen=$root/program/$tool.sh
            for panel in cold repeat; do "$frozen" run "$bin" "$panel" "$root"; done
            "$frozen" collect "$bin" "$root" "$root/report"
        fi ;;
    run|finish)
        (( $# == 4 )) && [[ $3 == cold || $3 == repeat ]] || usage
        root=$(realpath -e -- "$4")
        check_freeze
        "$runner" "$op" public "$bin" d10 "$3" "$root/$3/d10"
        check_freeze ;;
    collect)
        (( $# == 4 )) || usage
        root=$(realpath -e -- "$3")
        collect "$4" ;;
    *) usage ;;
esac
