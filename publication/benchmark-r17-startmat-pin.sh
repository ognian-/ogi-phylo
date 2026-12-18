#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
pin_d4() {
    (( $# == 3 )) || { echo "usage: $0 ARCHIVE_ROOT OUT_ROOT CPU" >&2; exit 1; }
    taskset -pc "$3" "$BASHPID" >/dev/null
    local here A H source bin
    here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
    A=$(realpath -e -- "$1")
    H=$(realpath -e -- "$2")
    source=$A/universal-spr-grammar.Y6PJCZcr/runs/d4/initial-cold/witness.pb
    bin=$A/larch3-r16.ukqoVen2/final/install/bin/larch3
    [[ $(sha256sum < "$source" |cut -d' ' -f1) == 6f5903d8d0eff71d7b2f5fa2a87b223c4c14b94cf03d74a89fb0ccd9d1a7793f ]]
    cmp "$H/cold-d4/run/source.pb" "$source"
    for label in cold-d4 k32-donor-000003-literal k32-donor-000003-normalized; do
        run=$H/$label/run
        out=$H/$label-check
        mkdir "$out"
        sha256sum -- "$source" "$bin" "$run/RESULT.json" "$run/witness.pb" > "$out/inputs.sha256"
        budget=(--seconds 75 --verify-work 1000000000 --memory-mib 4096)
        rc=0
        PATH=/nonexistent "$bin" certify --source "$source" --witness "$run/witness.pb" --no-improve \
            --work 24000000 "${budget[@]}" --out "$out/proof" > "$out/pin.json" 2>"$out/pin.err" || rc=$?
        [[ $rc == 0 || $rc == 3 ]]
        cmp "$source" "$out/proof/source.pb"
        cmp "$run/witness.pb" "$out/proof/witness.pb"
        PATH=/nonexistent "$bin" verify --certificate "$out/proof" "${budget[@]}" > "$out/checked.json"
        expected=$(awk -v keys='upper_bound actual_UA observations_sha256 reference_sha256' -f "$here/bench-json.awk" "$run/RESULT.json")
        actual=$(awk -v keys='upper_bound actual_ua observations_sha256 reference_sha256' -f "$here/bench-json.awk" "$out/checked.json")
        [[ $actual == "$expected" && $(awk -v keys='verified' -f "$here/bench-json.awk" "$out/checked.json") == true ]]
        sha256sum --quiet -c "$out/inputs.sha256"
        echo "$label $actual"
    done
    PATH=/nonexistent "$H/tools/checker/check" "$source" "$H/cold-d4/run"/{witness.pb,search/spr-leader.pb} > "$H/cold-d4-check/checker.tsv"
}
pin_d4 "$@"
