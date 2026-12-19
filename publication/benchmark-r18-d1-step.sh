#!/usr/bin/env bash
# Single native producer followed by an isolated source-and-proof replay.
set -euo pipefail
export LC_ALL=C
(( $# >= 5 )) || { echo 'usage: benchmark-r18-d1-step.sh CPU BINARY OUTPUT WORK SOURCE_OR_PARENT [OPTIONS...]' >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
cpu=$1
binary=$(realpath -e -- "$2")
out=$(realpath -m -- "$3")
cap=$4
parent=$(realpath -e -- "$5")
shift 5
mkdir -- "$out"
cd "$out"
invoke(){
    local name=$1 rc=0
    shift
    local args=(taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "$binary" "$@")
    printf '%q ' "${args[@]}" >"$name.cmd"
    printf '\n' >>"$name.cmd"
    "${args[@]}" >"$name.json" 2>"$name.err" || rc=$?
    echo "$rc" >"$name.exit"
    [[ $rc == 0 || ( $rc == 3 && $name == producer ) ]] || { cat "$name.err" >&2; return 1; }
}
field(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
if [[ -d $parent ]];then
    source=$parent/source.pb
    intake=(--resume "$parent")
    sha256sum -- "$binary" "$parent"/* >inputs.sha256
else
    source=$parent
    intake=(--source "$parent")
    sha256sum -- "$binary" "$parent" >inputs.sha256
fi
branch=(--branch-percent 0)
for arg in "$@";do if [[ $arg == --no-improve ]];then branch=();fi;done
invoke producer certify "${intake[@]}" --out "$out/run" --work "$cap" --seconds 1200 --memory-mib 8192 \
    --verify-work 120000000000 "${branch[@]}" "$@"
cmp "$source" run/source.pb
cmp producer.json run/RESULT.json
mkdir replay
cp -- run/{source.pb,proof.txt} replay/
invoke checked verify --certificate "$out/replay" --verify-work 120000000000 --seconds 600 --memory-mib 8192
identity='verified proof_version lower_bound upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 proof_sha256'
info=$(field checked.json "$identity")
[[ $info == "$(field producer.json "$identity")" ]]
read -r ok version lb ub ua obs ref source_hash proof_hash <<<"$info"
settings=$(awk '$1=="d1"{print $6,$9,$10}' "$here/benchmark-r16-release.tsv")
[[ $ok == true && $ua == 0 && "$ub $obs $ref" == "$settings" &&
   $proof_hash == "$(sha256sum replay/proof.txt|cut -d' ' -f1)" &&
   $source_hash == "$(sha256sum "$source"|cut -d' ' -f1)" ]]
if [[ -d $parent ]];then
    [[ $(field producer.json prior_proof_sha256) == "$(sha256sum "$parent/proof.txt"|cut -d' ' -f1)" ]]
    (( lb >= $(field "$parent/RESULT.json" lower_bound) ))
fi
awk -v name=discovery -f "$here/benchmark-banks.object.awk" producer.json >discovery.json
stats=$(field producer.json 'work verify_work starter_lower starter_blocks starter_intrinsic')
read -r w v _ <<<"$stats"
c=$(field checked.json verify_work)
(( w <= cap && v <= 120000000000 && c <= 120000000000 ))
sha256sum --quiet -c inputs.sha256
sha256sum -- inputs.sha256 *.json *.exit *.cmd run/* replay/* >files.sha256
printf '%s\t%s\t%s\t%s\t%s\t%s\n' "${out##*/}" "$lb" "$stats" "$c" "$proof_hash" "$((w+v+c))"
