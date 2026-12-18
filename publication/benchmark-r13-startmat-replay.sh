#!/usr/bin/env bash
# Independent native pin and replay. No optimization or donor production.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-startmat-replay: $*" >&2; exit 1; }
(( $# == 3 )) || die 'usage: benchmark-r13-startmat-replay.sh R12_ROOT RUN_DIR NEW_DIR'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
prior=$(realpath -e -- "$1")/startmat
run=$(realpath -e -- "$2")
bin="$prior/larch3"
s="$prior/founders/source.pb"
file_digest() { sha256sum < "$1" | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
object() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
[[ $(file_digest "$s") == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 &&
   $(file_digest "$bin") == 113cce87f9998f6039eeda7f8f07d61c6b8648e18176eab561e323dae09e1b69 &&
   $(file_digest "$prior/lower.checked.json") == 93d8215c9407a69bb7401131bb41e59c69a43173f0aca1e430603ed08356b5b4 &&
   $(file_digest "$prior/founders/search/LEDGER.jsonl") == 233cc8a3da56216bb92dd2359696a660bf062284cb9c9232c93bfa048a04671f ]] ||
    die 'unexpected R12 source, replay, ledger or binary'
read -r case_id start seconds limit rounds sha < "$run/parent.tsv"
caps=$(tab 720 30000000000 6)
case "$case_id" in
    pilot) parent=founder-9.pb; expected=59497; caps=$(tab 240 12000000000 1)
           pin=17ccfb56ad243164cf469b63563af86a50529d2d939cd03a8115cadb73237395 ;;
    leader) parent=search/spr-leader.pb; expected=59531
            pin=cf40275bfa8f934d32fd5f4847e0b7668a55f40e9d013d13756b24d0fcffbefc ;;
    owner) parent=founder-2.pb; expected=59520
           pin=f43846aa2a8ca92f250850256cec71b990e277a5a036a15ffa815a931c60ab34 ;;
    *) die 'unknown case' ;;
esac
[[ $start == "$expected" && $sha == "$pin" && $sha == "$(file_digest "$prior/founders/$parent")" ]] || die 'parent mismatch'
[[ $(tab "$seconds" "$limit" "$rounds") == "$caps" ]] || die 'unexpected paired budget'
cmp -- "$run/upstream-leader.jsonl" <(grep -F '"leader":true' "$prior/founders/search/LEDGER.jsonl")
drift=$(fields "$run/upstream-leader.jsonl" 'drift_completed')
mkdir -- "$3"
out=$(realpath -e -- "$3")
historical=$(fields "$prior/lower.checked.json" 'verified lower_bound observations_sha256 reference_sha256')
read -r verified lower observations reference <<< "$historical"
[[ $verified == true && $lower == 52783 ]] || die 'wrong historical evidence'
sha256sum -- "$bin" "$s" "$run/parent.tsv" "$prior/lower.checked.json" > "$out/inputs.sha256"
tab arm id round kind side parents verified total gain considered selected new_clades survived last_marginal work wall_ns path > "$out/lineage.tsv"
tab arm start tree ua gain above_warm_record gap seconds process_cpu_s search_work audit_work profile_work upstream_drift novel productive retained witness_sha256 > "$out/summary.tsv"
budget=( --verify-work 120000000000 --seconds 300 --memory-mib 4096 )
n=0
for arm in single diverse all; do
    d="$run/$arm"
    [[ -d $d ]] || continue
    n=$((n+1))
    file=$d/RESULT.json
    cmp -- "$prior/founders/$parent" "$d/source.pb"
    sha256sum -- "$file" "$d/source.pb" "$d/witness.pb" >> "$out/inputs.sha256"
    metrics=$(fields "$file" 'upper_bound actual_UA profile_work')
    read -r tree ua profile <<< "$metrics"
    settings=$(object "$file" settings | fields - 'refine seconds memory_mib threads donors guide_sites tbr_passes spr_seconds')
    [[ $settings == "$(tab true "$seconds" 8192 1 0 0 0 0)" ]] || die 'unexpected optimizer settings'
    trajectory=$(object "$file" trajectory | fields - 'arm work_limit work audit_work audited drift_eligible leader_drift')
    read -r mode cap work audit audited eligible pulses <<< "$trajectory"
    [[ $mode == "$arm" && $cap == "$limit" && $eligible == false && $pulses == 0 ]] || die 'trajectory mismatch'
    (( work<=limit-limit/5 && audit<=limit/5 )) || die 'work limit exceeded'
    [[ $(object "$file" founders | fields - round_limit) == "$rounds" ]] || die 'round limit differs'
    read -r wall user system < "$run/$arm.time"
    cpu=$(awk -v a="$user" -v b="$system" -v limit="$seconds" 'BEGIN{if(a+b>limit+0.01)exit 1;printf "%.3f",a+b}')
    novel=- productive=- retained=-
    if [[ $audited == true ]]; then
        coverage=$(object "$file" trajectory | fields - 'novel_clades productive_clades retained_clades')
        read -r novel productive retained <<< "$coverage"
        (( retained<=productive && productive<=novel )) || die 'inconsistent clade counts'
    fi
    object "$file" founders | awk -v arm="$arm" -v audited="$audited" -v start="$start" -v upper="$tree" \
      -v work="$work" -f "$here/benchmark-r13-startmat-lineage.awk" >> "$out/lineage.tsv"
    pin=$out/$arm
    cmd=( "$bin" certify --source "$s" --witness "$d/witness.pb" --out "$pin" --no-improve
          --work 600000000 "${budget[@]}" )
    printf '%q ' PATH=/nonexistent "${cmd[@]}" > "$out/$arm.pin.cmd"
    echo >> "$out/$arm.pin.cmd"
    rc=0
    PATH=/nonexistent "${cmd[@]}" > "$out/$arm.pin.json" 2> "$out/$arm.pin.err" || rc=$?
    [[ $rc == 0 || $rc == 3 ]] || die "could not pin $arm"
    cmp -- "$s" "$pin/source.pb"
    cmp -- "$d/witness.pb" "$pin/witness.pb"
    PATH=/nonexistent "$bin" verify --certificate "$pin" "${budget[@]}" > "$out/$arm.checked.json"
    literal=$(file_digest "$d/witness.pb")
    checked=$(fields "$out/$arm.checked.json" 'verified upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 witness_sha256 proof_sha256')
    [[ $checked == "$(tab true "$tree" "$ua" "$observations" "$reference" "$(file_digest "$s")" "$literal" "$(file_digest "$pin/proof.txt")")" ]] || die "bad $arm replay"
    tab "$arm" "$start" "$tree" "$ua" "$((start-tree))" "$((tree-59406))" "$((tree-lower))" "$wall" "$cpu" \
        "$work" "$audit" "$profile" "$drift" "$novel" "$productive" "$retained" "$literal" >> "$out/summary.tsv"
done
(( n )) || die 'no arms'
sha256sum --quiet -c "$out/inputs.sha256"
cat "$out/summary.tsv"
