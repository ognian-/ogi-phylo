#!/usr/bin/env bash
# One timed opening or continuation. Keep the parent and verification costs separate.
set -euo pipefail
export LC_ALL=C
(( $# >= 5 )) || { echo "usage: $0 BINARY CPU PARENT NEW_DIR BILLIONS [OPTIONS...]" >&2;exit 1; }
bin=$(realpath -e -- "$1")
cpu=$2
parent=$(realpath -e -- "$3")
dest=$4
billions=$5
shift 5
[[ $billions =~ ^[1-9][0-9]{0,2}$ ]]
taskset -cp "$cpu" $$ >/dev/null
mkdir -- "$dest"
cd "$dest"
if [[ -f $parent ]];then
    args=(--source "$parent")
    source=$parent
    sha256sum -- "$bin" "$parent" >inputs.sha256
else
    args=(--resume "$parent")
    source=$parent/source.pb
    sha256sum -- "$bin" "$parent"/{proof.txt,source.pb,RESULT.json,discovery.bin} >inputs.sha256
fi
invoke(){
    local label=$1 rc=0
    shift
    printf '%q ' env -i PATH=/nonexistent LC_ALL=C "$bin" "$@" >"$label.cmd"
    printf '\n' >>"$label.cmd"
    date -u >>timeline
    env -i PATH=/nonexistent LC_ALL=C "$bin" "$@" >"$label.json" 2>"$label.err" || rc=$?
    date -u >>timeline
    echo "$rc" >"$label.status"
    [[ $rc == 0 || ( $label == produce && $rc == 3 ) ]] || { cat "$label.err" >&2; exit 1; }
}
invoke produce certify "${args[@]}" --work "$((billions*1000000000))" --seconds 1200 --verify-work 120000000000 --memory-mib 8192 --out run --branch-percent 0 "$@"
cmp "$source" run/source.pb
cmp produce.json run/RESULT.json
invoke check verify --source run/source.pb --proof run/proof.txt --verify-work 120000000000 --memory-mib 8192 --seconds 1200
sha256sum --quiet -c inputs.sha256
sha256sum -- run/* *.cmd *.status *.json >outputs.sha256
