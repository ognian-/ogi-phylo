#!/usr/bin/env bash
# Continue the verified three-stage literal reconstruction, with a fixed
# per-call allowance. Earlier calls and verification stay in the ledger.
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo 'usage: benchmark-r17-integer-next.sh BINARY PRIOR OUTPUT CPU SECONDS' >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
binary=$(realpath -e -- "$1")
parent=$(realpath -e -- "$2")
out=$(realpath -m -- "$3")
cpu=$4
seconds=$5
[[ $cpu =~ ^[0-9]+$ && $seconds =~ ^[1-9][0-9]*$ ]] || exit 2
mkdir -- "$out"
printf '%q ' "$here/benchmark-r17-integer-next.sh" "$binary" "$parent" "$out" "$cpu" "$seconds" >"$out/trial.cmd"
printf '\n' >>"$out/trial.cmd"
cd "$parent"
sha256sum --quiet -c trial.sha256 inputs.sha256
for f in */files.sha256;do (cd "${f%/*}";sha256sum --quiet -c files.sha256);done
read -r last total verify replay <<<"$(awk '{p+=$5;v+=$6;r+=$7}END{printf "%d %.0f %.0f %.0f\n",$1,p,v,r}' stages.tsv)"
field(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
prior="$parent/$last/run"
identity='verified proof_version lower_bound upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 proof_sha256'
read -r good version floor upper ua obs ref source hash <<<"$(field "$prior/RESULT.json" "$identity")"
[[ $good == true && $(field "$parent/$last/checked.json" "$identity") == "$(field "$prior/RESULT.json" "$identity")" ]]
cd "$out"
sha256sum -- "$binary" "$parent"/{trial.sha256,literal.pb} >inputs.sha256
invoke(){
    local name=$1 rc=0
    shift
    printf '%q ' "$@" >"$name.cmd"
    printf '\n' >>"$name.cmd"
    "$@" >"$name.json" 2>"$name.err" || rc=$?
    echo "$rc" >"$name.exit"
    [[ $rc == 0 || ( $rc == 3 && $name == producer ) ]] || { cat "$name.err" >&2; return 1; }
}
start=$SECONDS
step=0
flat=0
run=(taskset -c "$cpu" env PATH=/nonexistent "$binary")
while ((floor < upper)); do
    remain=$((seconds - SECONDS + start - 60))
    (( remain >= 20 && verify < 120000000000 && replay < 120000000000 )) || break
    dir="$out/$step"
    mkdir "$dir"
    cd "$dir"
    options=()
    mode=grow
    if ((upper-floor <= 2 || flat >= 2)); then options+=(--probe refit); mode=refit; fi
    invoke producer "${run[@]}" certify --resume "$prior" --out "$dir/run" --branch-percent 0 "${options[@]}" \
        --work 120000000000 --verify-work "$((120000000000-verify))" --seconds "$remain" --memory-mib 8192
    cmp producer.json run/RESULT.json
    cmp "$parent/literal.pb" run/source.pb
    mkdir replay
    cp run/{proof.txt,source.pb} replay/
    invoke checked "${run[@]}" verify --certificate "$dir/replay" --verify-work "$((120000000000-replay))" --seconds 60 --memory-mib 8192
    [[ $(field checked.json "$identity") == "$(field producer.json "$identity")" ]]
    read -r ok version lb ub root o r s p <<<"$(field checked.json "$identity")"
    [[ $ok == true && $ub == "$upper" && $root == "$ua" && $o == "$obs" && $r == "$ref" &&
       $s == "$source" && $p == "$(sha256sum replay/proof.txt|cut -d' ' -f1)" &&
       $(field producer.json prior_proof_sha256) == "$hash" ]]
    read -r w v <<<"$(field producer.json 'work verify_work')"
    c=$(field checked.json verify_work)
    total=$((total+w))
    verify=$((verify+v))
    replay=$((replay+c))
    ((lb >= floor && lb <= upper && w <= 120000000000 && verify <= 120000000000 && replay <= 120000000000))
    sha256sum -- *.json *.exit *.cmd run/* replay/* >files.sha256
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
        "$step" "$mode" "$floor" "$lb" "$upper" "$w" "$v" "$c" "$total" "$verify" "$replay" |tee -a "$out/stages.tsv"
    if ((lb>floor));then flat=0;else flat=$((flat+1));fi
    hash=$p
    floor=$lb
    prior="$dir/run"
    step=$((step+1))
done
cd "$out"
sha256sum --quiet -c inputs.sha256
sha256sum -- trial.cmd inputs.sha256 stages.tsv */files.sha256 >trial.sha256
