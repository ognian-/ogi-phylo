#!/usr/bin/env bash
# Matched native continuations. Use the same input and cap in both arms.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r17-complement: $*" >&2; exit 1; }
(( $# == 6 || $# == 7 )) || die "usage: $0 BIN VERIFIER R15_OR_R16_ARCHIVE DEST CPU control|release [cold-d1|cold-d3|cold-d4]"
binary=$(realpath -e -- "$1")
checker=$(realpath -e -- "$2")
track=${7-d1}
case "$track" in
  d1)
    parent=$(realpath -e -- "$3/contact/complements/run")
    state=97f9e513b2e61743b7ee72c465eaf516c6ac664fb79e4878aaff19a8c287c69d
    cap=60000000000
    ;;
  cold-d1|cold-d3|cold-d4)
    parent=$(realpath -e -- "$3/cold/${track#cold-}/solution/certificate")
    case "$track" in
      cold-d1) state=61a35e3b72c68e8c43162988f9c2fe809d0657d85eaac7dd26854f99a8787f59;;
      cold-d3) state=339c1b28cecee8618cc682007021c033242bbeb3ab3d03df3cf3b391743e192a;;
      cold-d4) state=8a9404b05884b7746e9c7520d10042fd1b18ee263849ff4b2e4ae77165dd27b8;;
    esac
    cap=30000000000
    ;;
  *) die "unknown track";;
esac
cpu=$5
arm=$6
case "$arm" in
  release) extra=(--release);;
  control) extra=();;
  *) die "unknown arm";;
esac
[[ $cpu =~ ^[0-9]+$ ]] || die 'expected one logical CPU'
sha() { sha256sum < "$1" | cut -d' ' -f1; }
[[ $(sha "$parent/discovery.bin") == "$state" ]] || die 'parent mismatch'
if [[ $track == d1 ]]; then
    [[ $(sha "$parent/source.pb") == a035ef1e5a6b4e2b40b92634bb5926d1a556e4b2e977af0e0aafab1f2edafd4f &&
       $(sha "$parent/proof.txt") == 29f327a3750ab6203e487e4e184cb5a6ae408fe6f0ed8a2c45ee29f0edce2820 ]] ||
        die 'R15 parent mismatch'
fi
mkdir -p -- "$4"
out=$(realpath -e -- "$4")/$track-$arm
mkdir -- "$out"
sha256sum -- "$binary" "$checker" "$parent"/{source.pb,proof.txt,discovery.bin} > "$out/inputs.sha256"
limits=(--verify-work 120000000000 --seconds 1200 --memory-mib 4096)
invoke() {
    local stage=$1
    shift
    local cmd=(taskset -c "$cpu" env PATH=/nonexistent "$@")
    { printf '%q ' "${cmd[@]}"; echo; } > "$out/$stage.cmd"
    local status=0
    TIMEFORMAT="%3R %3U %3S"
    { time "${cmd[@]}" \
        > "$out/$stage.json" 2> "$out/$stage.stderr"; } 2> "$out/$stage.time" || status=$?
    echo "$status" > "$out/$stage.code"
    if [[ $stage == producer && $status == 3 ]] && grep -q '"status":"bounded"' "$out/$stage.json"; then return; fi
    (( !status )) || { cat "$out/$stage.stderr" >&2; die "$stage failed"; }
}
invoke producer "$binary" certify --resume "$parent" --out "$out/run" \
    --depth-sweeps 1 --pilot-rounds 1 --branch-percent 0 \
    --work "$cap" "${limits[@]}" "${extra[@]}"
cmp "$out/producer.json" "$out/run/RESULT.json"
mkdir "$out/audit"
cp "$out/run"/{source.pb,proof.txt} "$out/audit/"
invoke replay "$checker" verify --certificate "$out/audit" "${limits[@]}"
sha256sum -c --quiet "$out/inputs.sha256"
grep -q '"verified":true' "$out/replay.json" || die 'receipt did not verify'
grep -q "\"proof_sha256\":\"$(sha "$out/audit/proof.txt")\"" "$out/replay.json" || die 'wrong receipt'
