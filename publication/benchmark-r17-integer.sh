#!/usr/bin/env bash
# Single-worker literal-tree reconstruction. No external banks, donors,
# assignments or historical inequalities. Only this run may resume itself.
set -euo pipefail
export LC_ALL=C
(( $# >= 5 )) || { echo 'usage: benchmark-r17-integer.sh BINARY WITNESS OUTPUT CPU TOTAL_WORK [FIRST_LIMIT ...]' >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
binary=$(realpath -e -- "$1")
literal=$(realpath -e -- "$2")
out=$(realpath -m -- "$3")
cpu=$4
left=$5
test -x "$binary"
[[ $cpu =~ ^[0-9]+$ && $left =~ ^[1-9][0-9]*$ ]] || exit 2
mkdir -- "$out"
printf '%q ' "$here/benchmark-r17-integer.sh" "$binary" "$literal" "$out" "${@:4}" >"$out/trial.cmd"
printf '\n' >>"$out/trial.cmd"
shift 5
cp -- "$literal" "$out/literal.pb"
cd "$out"
sha256sum -- "$binary" "$literal" literal.pb >inputs.sha256
check=120000000000
audit=120000000000
step=0
start=$SECONDS
field(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
invoke(){
    local name=$1 rc=0
    shift
    printf '%q ' "$@" >"$name.cmd"
    printf '\n' >>"$name.cmd"
    "$@" >"$name.json" 2>"$name.err" || rc=$?
    echo "$rc" >"$name.exit"
    [[ $rc == 0 || ( $rc == 3 && $name == producer ) ]] || { cat "$name.err" >&2; return 1; }
}
run=(taskset -c "$cpu" env PATH=/nonexistent "$binary")
for limit in "$@" rest; do
    if [[ $limit == rest ]]; then limit=$left; fi
    [[ $limit =~ ^[1-9][0-9]*$ ]] && (( limit <= left && check > 0 && audit > 0 )) || exit 2
    mkdir "$out/$step"
    cd "$out/$step"
    clock=$((2400 - SECONDS + start))
    (( clock > 0 )) || exit 1
    if ((step==0)); then
        intake=(--source "$out/literal.pb" --starter-work 2400000000 --starter-seconds 300)
    else
        intake=(--resume "$out/$((step-1))/run")
    fi
    invoke producer "${run[@]}" certify "${intake[@]}" --out "$PWD/run" \
        --work "$limit" --verify-work "$check" --seconds "$clock" --memory-mib 8192 --branch-percent 0
    cmp producer.json run/RESULT.json
    cmp "$out/literal.pb" run/source.pb
    mkdir replay
    cp run/{proof.txt,source.pb} replay/
    invoke checked "${run[@]}" verify --certificate "$PWD/replay" --verify-work "$audit" --seconds 600 --memory-mib 8192
    identity='verified proof_version lower_bound upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 proof_sha256'
    [[ $(field producer.json "$identity") == "$(field checked.json "$identity")" ]]
    read -r ok solved work verify lower upper proof <<<"$(field producer.json 'verified globally_optimal work verify_work lower_bound upper_bound proof_sha256')"
    replay=$(field checked.json verify_work)
    [[ $ok == true && $proof == "$(sha256sum replay/proof.txt|cut -d' ' -f1)" ]]
    (( work <= limit && verify <= check && replay <= audit ))
    if ((step)); then
        [[ $(field producer.json prior_proof_sha256) == "$prior" ]]
        (( lower >= floor ))
    fi
    prior=$proof
    floor=$lower
    left=$((left-work))
    check=$((check-verify))
    audit=$((audit-replay))
    sha256sum -- *.json *.exit *.cmd run/* replay/* >files.sha256
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$step" "$limit" "$lower" "$upper" "$work" "$verify" "$replay" |tee -a "$out/stages.tsv"
    step=$((step+1))
    if [[ $solved == true ]]; then break; fi
done
cd "$out"
sha256sum --quiet -c inputs.sha256
sha256sum -- trial.cmd inputs.sha256 stages.tsv */files.sha256 >trial.sha256
