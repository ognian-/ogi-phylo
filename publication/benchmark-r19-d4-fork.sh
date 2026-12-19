#!/usr/bin/env bash
# Fork d4 after the first plateau. Charge the archived ordinary arm on every path.
# Usage: taskset -c CPU benchmark-r19-d4-fork.sh BIN R18 NEW_DIR dual|refit|star|after|again ROUNDS SIDE_CAP [SHARED_PATH]
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 6 || $# == 7 )) || die 'usage: run BIN R18 NEW_DIR dual|refit|star|after|again ROUNDS SIDE_CAP [SHARED_PATH]'
bin=$(realpath -e -- "$1")
r=$(realpath -e -- "$2")
mkdir -- "$3"
dest=$(realpath -e -- "$3")
policy=$4
rounds=$5
allowance=$6
src=$r/cold/d4/solution
start=$src/step-3
ordinary=$src/step-4
check=$r/final/install/bin/larch3
[[ $(digest "$check") == 113594911cfcdafce71f9d44bb09d56e720c271e1a14e65ee3d30e7acd36173a &&
   $(digest "$start/discovery.bin") == f2510ede82d0effad02776031863440280b542debc3400ba700eb4d854ff422d &&
   $(digest "$ordinary/discovery.bin") == 630b3a1d982717262ba5d89864543b3506d77b03a1833bc43f7b0871cb0ae7ec ]] || die 'wrong parent or verifier'
sha256sum "$bin" "$check" "$start"/{RESULT.json,source.pb,proof.txt,discovery.bin} "$ordinary"/{RESULT.json,source.pb,proof.txt,discovery.bin} > "$dest/inputs.sha256"
read -r primary primary_verify primary_ns < <(fields "$ordinary/RESULT.json" 'work verify_work elapsed_ns')
left=$((218000000000-primary))
checks=$((120000000000-6256958483-primary_verify))
(( allowance > 0 && allowance < left && rounds > 0 )) || die 'side-arm limits'
# Include the archived prefix and ordinary side when checking the time limit.
elapsed=$((1121659962522+primary_ns))
tab kind units checks elapsed_ns > "$dest/limits.tsv"
tab ordinary "$primary" "$primary_verify" "$elapsed" >> "$dest/limits.tsv"
produce() {
    local tag=$1 units=$2
    shift 2
    local dir=$dest/$tag rc=0 time_left=$(((3000000000000-elapsed)/1000000000))
    mkdir "$dir"
    (( time_left > 0 && units > 0 && units <= left && checks > 0 )) || die 'no budget remaining'
    local -a call=(env -i PATH=/nonexistent LC_ALL=C "$bin" "$@" --work "$units" --verify-work "$checks" --memory-mib 16384 --seconds "$time_left" --out "$dir/run")
    tab "$tag" "$units" "$checks" "$elapsed" >> "$dest/limits.tsv"
    printf '%q ' "${call[@]}" > "$dir/produce.cmd"
    echo >> "$dir/produce.cmd"
    { time "${call[@]}" > "$dir/result.json" 2> "$dir/stderr"; } 2> "$dir/time.txt" || rc=$?
    echo "$rc" > "$dir/produce.code"
    [[ $rc == 0 || $rc == 3 ]] && [[ -s $dir/run/proof.txt ]] || { cat "$dir/stderr" >&2; exit 1; }
    cmp "$dir/result.json" "$dir/run/RESULT.json"
    cmp "$start/source.pb" "$dir/run/source.pb"
    mkdir "$dir/replay"
    cp "$dir/run"/{source.pb,proof.txt} "$dir/replay/"
    env -i PATH=/nonexistent LC_ALL=C "$check" verify --certificate "$dir/replay" --verify-work 120000000000 \
        --seconds 1200 --memory-mib 16384 > "$dir/verified.json" 2> "$dir/verify.stderr"
    local w v t lb
    read -r w v t lb < <(fields "$dir/result.json" 'work verify_work elapsed_ns lower_bound')
    [[ $(fields "$dir/verified.json" 'verified lower_bound upper_bound actual_ua source_sha256 proof_sha256') == \
       "$(tab true "$lb" 14227 0 "$(digest "$start/source.pb")" "$(digest "$dir/run/proof.txt")")" ]] || die 'replay mismatch'
    (( w <= units && v <= checks )) || die 'limit exceeded'
    left=$((left-w))
    checks=$((checks-v))
    elapsed=$((elapsed+t))
    tab "$tag" "$lb" "$w" "$v" "$t" "$left"
}
if [[ $policy == after ]]; then
    # Continue a completed fork, keeping the full recorded cost of each input.
    shared=$(realpath -e -- "${7:?completed fork directory}")
    sha256sum --quiet -c "$shared/inputs.sha256"
    cat "$shared/inputs.sha256" >> "$dest/inputs.sha256"
    cp "$shared/limits.tsv" "$dest/"
    for tag in side merge tail; do
        cp -R "$shared/$tag" "$dest/"
        read -r w v t < <(fields "$shared/$tag/result.json" 'work verify_work elapsed_ns')
        [[ $(fields "$shared/$tag/verified.json" 'verified proof_sha256') == \
           "$(tab true "$(digest "$shared/$tag/run/proof.txt")")" ]] || die 'broken shared receipt'
        left=$((left-w))
        checks=$((checks-v))
        elapsed=$((elapsed+t))
    done
    (( allowance <= left )) || allowance=$left
    produce star "$allowance" refit --resume "$dest/tail/run" --rounds "$rounds" --star-shapes --fast --incremental
    sha256sum --quiet -c "$dest/inputs.sha256"
    exit 0
fi
if [[ $policy == star || $policy == again ]]; then
    [[ $(digest "$src/step-6/discovery.bin") == 4ee5fa7d38b04a2899908c2c03560ede3a97906d2c7758b6e7b22dacc6bee13d ]] || die 'wrong star input'
    sha256sum "$src"/step-{5,6}/{RESULT.json,source.pb,proof.txt,discovery.bin} >> "$dest/inputs.sha256"
    # Charge all three prior calls. Preserve the original observed elapsed
    # time through step 6, including the controller overhead between calls.
    for tag in step-5 step-6; do
        read -r w v < <(fields "$src/$tag/RESULT.json" 'work verify_work')
        left=$((left-w))
        checks=$((checks-v))
    done
    elapsed=1608299331561
    if [[ $policy == again ]]; then
        shared=$(realpath -e -- "${7:?prior star experiment}")
        sha256sum --quiet -c "$shared/inputs.sha256"
        cp "$shared/limits.tsv" "$dest/"
        cp -R "$shared/star" "$dest/"
        read -r w v t < <(fields "$shared/star/result.json" 'work verify_work elapsed_ns')
        left=$((left-w))
        checks=$((checks-v))
        elapsed=$((elapsed+t))
        produce again "$allowance" refit --resume "$dest/star/run" --rounds "$rounds" --star-shapes --fast --incremental
    else
        produce star "$allowance" refit --resume "$src/step-6" --rounds "$rounds" --star-shapes --fast --incremental
    fi
    sha256sum --quiet -c "$dest/inputs.sha256"
    exit 0
fi
if (( $# == 7 )); then
    # A second tail shares both completed branches and the same merge.
    # Reuse their receipts, charging all upstream work and elapsed time.
    shared=$(realpath -e -- "$7")
    cmp "$shared/inputs.sha256" "$dest/inputs.sha256"
    grep -F -- "--pilot-rounds $rounds " "$shared/side/produce.cmd" >/dev/null
    [[ $(awk -F'\t' '$1=="side"{print $2}' "$shared/limits.tsv") == "$allowance" ]] || die 'different side cap'
    for tag in side merge; do
        cp -R "$shared/$tag" "$dest/"
        awk -F'\t' -v tag="$tag" '$1==tag' "$shared/limits.tsv" >> "$dest/limits.tsv"
        read -r w v t < <(fields "$shared/$tag/result.json" 'work verify_work elapsed_ns')
        left=$((left-w))
        checks=$((checks-v))
        elapsed=$((elapsed+t))
    done
    cap=$left
    (( cap < 48000000000 )) || cap=48000000000
    produce first "$cap" refit --resume "$dest/merge/run" --rounds 1 --sweeps 4 --fast --incremental
    if (( left >= 15000000000 )); then
        tail_rounds=2
        (( left < 26000000000 )) || tail_rounds=3
        cap=$left
        (( cap < 32000000000 )) || cap=32000000000
        produce last "$cap" refit --resume "$dest/first/run" --rounds "$tail_rounds" --sweeps 4 --fast --incremental
    fi
    sha256sum --quiet -c "$dest/inputs.sha256"
    exit 0
fi
case "$policy" in
    dual) produce side "$allowance" certify --resume "$start" --dual-shapes --portfolios --pilot-rounds "$rounds" --branch-percent 0 ;;
    refit) produce side "$allowance" refit --resume "$start" --dual-shapes --rounds "$rounds" --fast --incremental ;;
    *) die 'unknown arm' ;;
esac
produce merge "$left" refit --resume "$ordinary" --donor "$dest/side/run" --mode transfer --fast --deduplicate
if (( left >= 15000000000 )); then
    tail_rounds=1
    (( left < 26000000000 )) || tail_rounds=3
    produce tail "$left" refit --resume "$dest/merge/run" --rounds "$tail_rounds" --sweeps 4 --fast --incremental
fi
sha256sum --quiet -c "$dest/inputs.sha256"
