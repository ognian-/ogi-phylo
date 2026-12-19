#!/usr/bin/env bash
# The two clocks run on disjoint masks with a common donor-free starting tree.
# The separate replacement experiment takes a donor from the frozen R17 audit.
set -euo pipefail
export LC_ALL=C
run_r18_trial() {
    (( $# == 5 || $# == 6 )) || { echo "usage: $0 ARCHIVE_ROOT BIN OUT CPUS {short|long|scout1|scout2} [RULE]" >&2; exit 1; }
    local A B P H R F label src scout hash dest seconds rc
    local -a opts inputs cmd
    A=$(realpath -e -- "$1")
    B=$(realpath -e -- "$2")
    P=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
    mkdir -p "$3"
    H=$(realpath -e -- "$3")
    R=$A/larch3-r17.beSc2vA4
    F=$R/repeat/Startmat/solution/optimization/search
    src=$F/spr-leader.pb
    [[ $(sha256sum < "$src" |cut -d' ' -f1) == 05438077ee88b8ae4f1e39198465c65f7cef5cc79e8f65a6b1005565aab6f5e3 ]]
    cmp "$R/cold/Startmat/solution/optimization/search/spr-leader.pb" "$src"
    label=$5
    inputs=("$B" "$src")
    case $label in
        short|long)
            [[ $# == 5 && $4 =~ ^([0-9]+),([0-9]+)$ && ${BASH_REMATCH[1]} != "${BASH_REMATCH[2]}" ]]
            seconds=165
            if [[ $label == long ]]; then seconds=336; fi
            opts=(--founders --founder-arm single --seconds 640 --threads 2 --memory-mib 16384
                  --plateau-spr-seconds 340 --leader-seconds "$seconds" --leader-pulses 16 --scout-waves 2)
            ;;
        scout1|scout2)
            [[ $# == 6 && $4 =~ ^[0-9]+$ && $6 =~ ^[1-9][0-9]*$ ]]
            scout=$F/spr-donor-00000${label: -1}.pb
            hash=680a01a02e0925ef5882df2521710d226c71bb77ebe4043cd061f2507eed4a6f
            if [[ $label == scout2 ]]; then hash=8f9641b14b35ff94a3df004a64e32488ee09b473271e291aa96e68ff050b5cf0; fi
            [[ $(sha256sum < "$scout" |cut -d' ' -f1) == "$hash" ]]
            inputs+=("$scout")
            label=$label-r$6
            opts=(--refine --founder-arm horizon --literal-start --threads 1 --memory-mib 8192
                  --seconds 1800 --donor "$scout" --replace-rule "$6" --founder-horizon 3 --family-work 16000000000)
            ;;
        *) exit 2;;
    esac
    dest=$H/$label
    mkdir "$dest"
    taskset -pc "$4" "$BASHPID" > "$dest/affinity"
    sha256sum -- "${inputs[@]}" > "$dest/inputs.sha256"
    cmd=("$B" optimize --source "$src" --seed 799403361 --founder-rounds 1 --founder-work 12000000000
         "${opts[@]}" --out "$dest/run")
    printf '%q ' taskset -c "$4" env PATH=/nonexistent "${cmd[@]}" > "$dest/invoke.cmd"
    echo >> "$dest/invoke.cmd"
    TIMEFORMAT='%3R %3U %3S'
    date -u > "$dest/start"
    rc=0
    { time PATH=/nonexistent "${cmd[@]}" > "$dest/stdout" 2> "$dest/stderr" || rc=$?; } 2> "$dest/time"
    date -u > "$dest/end"
    echo "$rc" > "$dest/code"
    cat "$dest/time" "$dest/stdout" "$dest/stderr"
    [[ $rc == 0 || $rc == 3 ]]
    cmp "$src" "$dest/run/source.pb"
    if [[ -v scout ]]; then cmp "$scout" "$dest/run/input-0.pb"; fi
    sha256sum --quiet -c "$dest/inputs.sha256"
    (cd "$dest" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
    "$P/benchmark-r18-startmat-check.pl" "$A" "$dest"
}
run_r18_trial "$@"
