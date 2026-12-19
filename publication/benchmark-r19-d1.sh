#!/usr/bin/env bash
# One d1 treatment. Require an exclusive output directory for every trial.
# Archive the command and exit status even when a native producer fails.
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo "usage: $0 ARCHIVE_ROOT BINARY D1_ROOT CPU TRIAL" >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
A=$(realpath -e -- "$1")
bin=$(realpath -e -- "$2")
root=$(realpath -e -- "$3")
cpu=$4
trial=$5
r18=$A/larch3-r18.5ojYkZo9
check=$r18/final/install/bin/larch3
source_dir=$r18/cold/d1/solution
file_digest() { sha256sum < "$1" | cut -d' ' -f1; }
[[ $cpu =~ ^[0-9]+$ && -x $bin &&
   $(file_digest "$check") == 113594911cfcdafce71f9d44bb09d56e720c271e1a14e65ee3d30e7acd36173a &&
   $(file_digest "$source_dir/witness.pb") == 5c3b8323043d03fed0c3da2f3585f50d3ff42f89345fb83d4f64d8db2a34de19 &&
   $(file_digest "$source_dir/step-1/proof.txt") == 3b7c755ab93c5396a40e3964ccef987aadba4b4eb338ac701a7e07d0725ada5d &&
   $(file_digest "$source_dir/step-1/discovery.bin") == 9151fbc5818dc44b309252df4316b8867dca6080ae42ace7833f53bfdaa8d74c ]]
opening=${trial%%-*}
parent=$source_dir/step-1
case "$opening" in
    classic) parent=$root/classic/run ;;
    challenger) ;;
    prepared)
        parent=$A/larch3-r15.yQd8R5mf/contact/complements/run
        [[ $(file_digest "$parent/discovery.bin") == 97f9e513b2e61743b7ee72c465eaf516c6ac664fb79e4878aaff19a8c287c69d ]]
        ;;
    *) exit 2 ;;
esac
out=$root/$trial
donor_files=()
seconds=1200
certify() {
    taskset -c "$cpu" "$here/benchmark-r18-d1-step.sh" "$cpu" "$bin" "$out" "$1" "$parent" "${@:2}"
}
case "$trial" in
    classic)
        parent=$source_dir/witness.pb
        certify 40000000000 --starter classic --starter-work 19200000000 --starter-seconds 360
        exit ;;
    classic-first-base) certify 48000000000 --portfolios --pilot-rounds 1; exit ;;
    classic-first-dual) certify 48000000000 --dual-shapes --pilot-rounds 1 ;;
    classic-base|challenger-base) certify 48000000000 --portfolios --pilot-rounds 4; exit ;;
    classic-dual|challenger-dual) certify 48000000000 --dual-shapes --pilot-rounds 4 ;;
    challenger-fit-dual-depth|challenger-fit-dual-release)
        parent=$root/challenger-fit-dual/run
        opts=(--depth-sweeps 1 --pilot-rounds 1)
        if [[ $trial == *-release ]]; then opts+=(--release); fi
        certify 24000000000 "${opts[@]}"
        exit ;;
    challenger-depth|prepared-depth) certify 24000000000 --depth-sweeps 1 --pilot-rounds 1; exit ;;
    challenger-release|prepared-release) certify 24000000000 --depth-sweeps 1 --pilot-rounds 1 --release; exit ;;
    classic-old-*|challenger-old-*)
        [[ $trial =~ ^(classic|challenger)-old-(cold-)?(transfer|shapes)$ || $trial == classic-old-long-transfer ]]
        cap=96000000000
        if [[ $trial == classic-old-long-transfer ]]; then cap=192000000000; fi
        donor=$r18/receipts/d1/historical
        [[ ! -e $donor/discovery.bin &&
           $(file_digest "$donor/proof.txt") == e035190495869af5a803e3e3bcf22cb6fe222ad3e8c7d51686c5672dbc9f215f &&
           $(file_digest "$donor/source.pb") == e886502604a6644925d36a8d1329da69ca77cdc228c57eb0b6d64dada150757f ]]
        donor_files=("$donor"/{source.pb,proof.txt})
        opts=(--donor "$donor" --mode "${trial##*-}" --deduplicate)
        if [[ $trial == *-old-cold-* ]]; then opts+=(--cold); seconds=600; fi ;;
    classic-star*|challenger-star*)
        [[ $trial =~ ^(classic|challenger)-star(2|3|-control)?$ ]]
        cap=25000000000
        opts=(--rounds 1 --incremental)
        if [[ $trial != *-control ]]; then opts+=(--star-shapes); fi ;;
    classic-fit-base|challenger-fit-base|classic-fit-dual|challenger-fit-dual|classic-fit-first-base|classic-fit-first-dual)
        cap=96000000000
        rounds=2
        if [[ $trial == *-first-* ]]; then rounds=1; fi
        opts=(--rounds "$rounds" --incremental)
        if [[ $trial == *-dual ]]; then opts+=(--dual-shapes); fi ;;
    classic-*-warm|classic-*-cold|challenger-*-warm|challenger-*-cold)
        [[ $trial =~ ^(classic|challenger)-(fit-)?(base|dual)-(warm|cold)$ ]]
        parent=$root/${trial%-*}/run
        cap=80000000000
        opts=()
        if [[ $trial == *-cold ]]; then opts+=(--cold); fi ;;
    *) echo "Unknown treatment $trial" >&2; exit 2 ;;
esac

invoke() {
    local label=$1 rc=0
    shift
    local cmd=(taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "$@")
    printf '%q ' "${cmd[@]}" >"$label.cmd"
    printf '\n' >>"$label.cmd"
    TIMEFORMAT='%3R %3U %3S'
    { time "${cmd[@]}" > "$label.json" 2> "$label.err" || rc=$?; } 2> "$label.time"
    echo "$rc" > "$label.exit"
    (( rc == 0 )) || { cat "$label.err" >&2; return 1; }
}
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
if [[ ${cap-} ]]; then
    mkdir -- "$out"
    cd "$out"
    sha256sum -- "$bin" "$parent"/{proof.txt,source.pb,RESULT.json,discovery.bin} "${donor_files[@]}" > inputs.sha256
    invoke producer "$bin" refit --resume "$parent" --out "$out/run" --history --fast "${opts[@]}" \
        --work "$cap" --seconds "$seconds" --verify-work 120000000000 --memory-mib 8192
    cmp producer.json run/RESULT.json
    cmp "$parent/source.pb" run/source.pb
    [[ $(fields producer.json history_sha256) == "$(file_digest run/HISTORY.tsv)" ]]
    read -r work verify <<<"$(fields producer.json 'work verify_work')"
    (( work <= cap && verify <= 120000000000 ))
    mkdir replay
    cp -- run/{proof.txt,source.pb} replay/
    invoke checked "$check" verify --certificate "$out/replay" --verify-work 120000000000 --seconds 600 --memory-mib 8192
else
    cd "$out"
    invoke installed "$check" verify --certificate "$out/replay" --verify-work 120000000000 --seconds 600 --memory-mib 8192
    keys='verified lower_bound upper_bound proof_sha256 source_sha256 observations_sha256 reference_sha256 actual_ua'
    [[ $(fields checked.json "$keys") == "$(fields installed.json "$keys")" ]]
fi
sha256sum -- "$check" > checker.sha256
keys='verified lower_bound upper_bound proof_version gap'
[[ $(fields checked.json "$keys") == "$(fields producer.json "$keys")" &&
   $(fields checked.json 'verified upper_bound actual_ua') == $'true\t11870\t0' &&
   $(fields checked.json source_sha256) == "$(file_digest "$source_dir/witness.pb")" &&
   $(fields checked.json proof_sha256) == "$(file_digest run/proof.txt)" &&
   $(fields checked.json 'observations_sha256 reference_sha256') == "$(fields "$source_dir/RESULT.json" 'observations_sha256 reference_sha256')" ]]
sha256sum --quiet -c inputs.sha256
sha256sum -- inputs.sha256 checker.sha256 *.json *.exit *.cmd *.time run/* replay/* > audit.sha256
echo "$trial $(fields checked.json 'lower_bound upper_bound proof_sha256 verify_work')"
