#!/usr/bin/env bash
# Compare two ways of using one automatically acquired alternate partition
# with the same cap on a single bank. The acquisition is charged to BOTH arms.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-rotate: $*" >&2; exit 1; }
(( $# == 4 || $# == 5 )) || die 'usage: benchmark-r13-rotate.sh BINARY R12_DIR NEW_DIR VERIFIER [EXISTING_RUNS]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
parent=$(realpath -e -- "$2/d4late")
verify=$(realpath -e -- "$4")
mkdir -- "$3"
out=$(realpath -e -- "$3")
runs=$out
if [[ $# == 5 ]]; then runs=$(realpath -e -- "$5"); fi
sha256sum -- "$bin" "$verify" "$here/benchmark-r13-rotate.sh" "$parent"/{source.pb,proof.txt,discovery.bin} > "$out/inputs.sha256"
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
work=300000000000
check=100000000000
keys='lower_bound upper_bound prior donor_prior numerator denominator paid other_paid final_rows pricing_work round_pricing_work work verify_work peak_bytes history_frames converged'
printf 'arm\tproof\t%s\tpath_work\tpath_verify_work\n' "${keys// /$'\t'}" > "$out/results.tsv"
run() {
    local name=$1 w=$2 v=$3 dest=$runs/$1 clean=$out/check-$1
    local report=$dest/RESULT.json flag=--certificate info p q part
    shift 3
    if [[ $# -lt 1 ]]; then die 'empty arm'; fi
    if [[ $runs == "$out" ]]; then
        local -a cmd=( "$bin" refit --history --resume "$parent" "$@" --out "$dest"
            --work "$w" --verify-work "$v" --memory-mib 4096 --seconds 3600 )
        printf '%q ' PATH=/nonexistent "${cmd[@]}" > "$out/$name.cmd"
        echo >> "$out/$name.cmd"
        PATH=/nonexistent "${cmd[@]}" > "$out/$name.json" 2> "$out/$name.err"
        cmp "$out/$name.json" "$report"
    fi
    [[ $(fields "$report" history_sha256) == $(sha256sum < "$dest/HISTORY.tsv" | cut -d' ' -f1) ]] || die 'changed history'
    mkdir -- "$clean"
    if [[ -f $dest/JOIN.txt ]]; then
        flag=--joint
        cp -- "$dest/JOIN.txt" "$clean/"
        for part in "$dest"/part-*; do
            mkdir "$clean/${part##*/}"
            cp -- "$part"/{proof.txt,source.pb} "$clean/${part##*/}/"
        done
    else
        cp -- "$dest"/{proof.txt,source.pb} "$clean/"
        if [[ -f $dest/plan.txt ]]; then cp -- "$dest/plan.txt" "$clean/"; fi
    fi
    PATH=/nonexistent "$verify" verify "$flag" "$clean" --seconds 1200 --verify-work "$check" --memory-mib 4096 > "$clean/replay.json"
    [[ $(fields "$clean/replay.json" 'verified lower_bound upper_bound') == "$(fields "$report" 'verified lower_bound upper_bound')" &&
       $(fields "$report" verified) == true ]] || die 'verification mismatch'
    p=$(fields "$report" work)
    q=$(fields "$report" verify_work)
    (( p <= w && q <= v )) || die 'arm overspent its cap'
    info=$(fields "$report" "$keys")
    printf '%s\t%s\t%s\t%d\t%d\n' "$name" "${flag#--}" "$info" "$((work-w+p))" "$((check-v+q))" | tee -a "$out/results.tsv"
}
run rotated "$work" "$check" --fast --rotate 2 --deduplicate --rounds 1
remain=$((work-$(fields "$runs/rotated/RESULT.json" work)))
checks=$((check-$(fields "$runs/rotated/RESULT.json" verify_work)))
(( remain > 0 && checks > 0 )) || die 'acquisition exhausted the cap'
run shared "$remain" "$checks" --fast --mode transfer --donor "$runs/rotated" --deduplicate
run private "$remain" "$checks" --mode joint --donor "$runs/rotated" --allow-single
run long "$work" "$check" --fast --rounds 4
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
