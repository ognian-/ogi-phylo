#!/usr/bin/env bash
# Replay an R12 Startmat archive without repeating optimization. The R5
# receipt pins its own source. New witnesses require their own pinned
# receipts and matching named observations and reference before pairing.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r12-startmat-replay: $*" >&2; exit 1; }
(( $# == 3 )) || die 'usage: benchmark-r12-startmat-replay.sh RESULTS_ROOT STARTMAT_DIR NEW_DIR'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
a=$(realpath -e -- "$1")
run=$(realpath -e -- "$2")
bin="$a/larch3-activation.r4byyuCr/verified/install/bin/larch3"
s="$a/startmat-matoptimize-plateau.vovZicRi/baseline/verify/tree.native.pb"
prior="$a/larch3-reconstruction.NDxMK0g2/large/fresh-Startmat/run/certificate"
file_digest() { sha256sum < "$1" | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
object() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
[[ $(file_digest "$s") == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 &&
   $(file_digest "$bin") == d0205e6aef2fe1a44102993d1d2513c3595b8ec87f50df2d0679215de3295d4a &&
   $(file_digest "$prior/proof.txt") == c7f91087815293d95d93ba86f7ce4e418caf8cf5742a3d71fe3fbf4966e8ecce &&
   $(file_digest "$prior/source.pb") == 4b5ffd0b5c670f2c0a29669e4e9fa934368e3e9e41bc0323672a3cbb4c7f4e94 ]] ||
  die 'changed founder, verifier or R5 evidence'
mkdir -- "$3"
out=$(realpath -e -- "$3")
sha256sum -- "$bin" "$s" "$prior"/{source.pb,proof.txt} "$run"/{control,founders}/{RESULT.json,source.pb,witness.pb} > "$out/inputs.sha256"
budget=( --verify-work 120000000000 --seconds 300 --memory-mib 4096 )
observations=d3546abc251dcf8e9619a4111544120e9f74f8efce585a6fdcdff8e9af30c65b
reference=cda82fbabbb49c02998325494f1f32c8a004ef3d3a99d277389fafdcca5ab7cc
verify_receipt() {
    local name=$1 dir=$2
    shift 2
    local -a cmd=( "$bin" verify --source "$dir/source.pb" --proof "$dir/proof.txt" "$@" "${budget[@]}" )
    printf '%q ' PATH=/nonexistent "${cmd[@]}" > "$out/$name.replay.cmd"
    echo >> "$out/$name.replay.cmd"
    { time PATH=/nonexistent "${cmd[@]}" > "$out/$name.checked.json" 2> "$out/$name.replay.err"; } 2> "$out/$name.replay.timing"
    local actual expected
    actual=$(fields "$out/$name.checked.json" 'verified observations_sha256 reference_sha256 source_sha256 proof_sha256')
    expected=$(tab true "$observations" "$reference" "$(file_digest "$dir/source.pb")" "$(file_digest "$dir/proof.txt")")
    [[ $actual == "$expected" ]] || die "verification failed for $name"
}
verify_receipt lower "$prior"
[[ $(fields "$out/lower.checked.json" 'proof_version lower_bound') == "$(tab 4 52783)" ]] || die 'R5 lower changed'
tab arm tree ua gap_to_lower above_warm_record search_ns leader passes drift donors rounds replay_work witness_sha256 > "$out/summary.tsv"
for arm in control founders; do
    d="$run/$arm"
    cmp -- "$s" "$d/source.pb"
    status=$(fields "$d/RESULT.json" 'controller source_kind observations_sha256 reference_sha256')
    [[ $status == "$(tab optimize TREE "$observations" "$reference")" ]] || die "unexpected $arm source"
    config=$(object "$d/RESULT.json" settings | fields - 'refine seconds memory_mib threads pinned seed donors guide_sites spr_seconds tbr_passes')
    [[ $config == "$(tab false 2400 16384 4 true 799403361 0 0 900 0)" ]] || die "unexpected $arm search settings"
    result=$(fields "$d/RESULT.json" 'upper_bound actual_UA wall_ns')
    read -r tree ua elapsed <<< "$result"
    lead=$(object "$d/RESULT.json" leader | fields - 'total full_passes drift')
    read -r leader passes drift <<< "$lead"
    donors=$(object "$d/RESULT.json" handoff | fields - generated)
    rounds=0
    if [[ $arm == founders ]]; then
        rounds=$(object "$d/RESULT.json" founders | fields - rounds)
    fi
    pin="$out/$arm-replay"
    if [[ -d $run/$arm-replay ]]; then
        mkdir -- "$pin"
        cp -- "$run/$arm-replay"/{source.pb,witness.pb,proof.txt} "$pin/"
    else
        cmd=( "$bin" certify --source "$s" --witness "$d/witness.pb" --out "$pin" --no-improve
            --work 600000000 "${budget[@]}" )
        printf '%q ' PATH=/nonexistent "${cmd[@]}" > "$out/$arm.pin.cmd"
        echo >> "$out/$arm.pin.cmd"
        rc=0
        { time PATH=/nonexistent "${cmd[@]}" > "$out/$arm.pin.json" 2> "$out/$arm.pin.err" || rc=$?; } 2> "$out/$arm.pin.timing"
        [[ $rc == 0 || $rc == 3 ]] || die "pinning $arm failed with exit $rc"
    fi
    cmp -- "$s" "$pin/source.pb"
    cmp -- "$d/witness.pb" "$pin/witness.pb"
    verify_receipt "$arm" "$pin" --witness "$pin/witness.pb"
    literal=$(file_digest "$d/witness.pb")
    checked=$(fields "$out/$arm.checked.json" 'upper_bound actual_ua witness_sha256')
    [[ $checked == "$(tab "$tree" "$ua" "$literal")" ]] || die "replayed $arm literal changed"
    work=$(fields "$out/$arm.checked.json" verify_work)
    tab "$arm" "$tree" "$ua" "$((tree-52783))" "$((tree-59406))" "$elapsed" "$leader" "$passes" "$drift" "$donors" "$rounds" "$work" "$literal" >> "$out/summary.tsv"
done
sha256sum --quiet -c "$out/inputs.sha256"
cat "$out/summary.tsv"
