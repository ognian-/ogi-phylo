#!/usr/bin/env bash
# All fresh d4 search runs use the installed R16 binary.
set -euo pipefail
export LC_ALL=C
main_d4() {
(( $# >= 4 )) || { echo "usage: $0 ARCHIVE_ROOT OUT_ROOT CPU cold|single|k32 [labels...]" >&2; exit 1; }
A=$(realpath -e -- "$1")
mkdir -p "$2"
E=$(realpath -e -- "$2")
cpu=$3 action=$4
shift 4
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$A/larch3-r16.ukqoVen2/final/install/bin/larch3
src=$A/universal-spr-grammar.Y6PJCZcr/runs/d4/initial-cold/witness.pb
D=$A/larch3-reconstruction.NDxMK0g2/lead/adaptive/search
taskset -pc "$cpu" "$BASHPID" >/dev/null
[[ $(sha256sum < "$bin" |cut -d' ' -f1) == fe5319c78e1b13f7ac5f3fedec84ab5b91264ca6c01f11e16f576950e7493e1d ]]
[[ $(sha256sum < "$src" |cut -d' ' -f1) == 6f5903d8d0eff71d7b2f5fa2a87b223c4c14b94cf03d74a89fb0ccd9d1a7793f ]]
run_trial() {
    local d=$1 tree=$2
    shift 2
    mkdir "$d"
    sha256sum "$tree" "$bin" > "$d/inputs.sha256"
    local cmd=(taskset -c "$cpu" env PATH=/nonexistent "$bin" optimize "$@" --out "$d/run")
    printf '%q ' "${cmd[@]}" > "$d/invoke.cmd"
    date -u > "$d/start"
    local rc=0
    { time "${cmd[@]}" > "$d/stdout" 2> "$d/stderr" || rc=$?; } 2> "$d/time"
    date -u > "$d/end"
    echo "$rc" > "$d/code"
    cat "$d"/{time,stdout,stderr}
    [[ $rc == 0 || $rc == 3 ]]
    cmp "$tree" "$d/run/source.pb"
}
if [[ $action == cold ]]; then
    run_trial "$E/cold-d4" "$src" --source "$src" --threads 1 --seed 799403361 --seconds 790 \
        --plateau-spr-seconds 680 --tbr-work 500000000 --tbr-passes 7 --memory-mib 16384
    return
fi
[[ $action == single || $action == k32 ]]
if (( !$# )); then set -- leader donor-00000{0..3}; fi
for label in "$@"; do
    for mode in literal normalized; do
        tree="$D/spr-$label.pb"
        digest=$(awk -v f="spr-$label.pb" '$2==f{print $1}' "$here/benchmark-r17-startmat-d4.sha256")
        [[ $(sha256sum < "$tree" |cut -d' ' -f1) == "$digest" ]]
        base=$E/d4-$label-$mode
        if [[ $action == single ]]; then
            flags=()
            if [[ $mode == literal ]]; then flags=(literal); fi
            "$here/benchmark-r15-startmat.sh" "$bin" "$tree" "$digest" "$base" "$cpu" single 12000000000 1 "${flags[@]}"
        else
            if [[ $mode == normalized ]]; then tree="$base/run/founder-1.pb"; fi
            run_trial "$E/k32-$label-$mode" "$tree" --refine --source "$tree" --threads 1 --seconds 120 \
                --memory-mib 8192 --tbr-passes 3 --tbr-work 500000000
        fi
    done
done
}
main_d4 "$@"
