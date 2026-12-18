#!/usr/bin/env bash
# Check every credited literal with the R12 profile library. Independently
# pin and replay the final witness on the original R12 source in fresh CLI
# processes. Omission scores never enter the primary work curve.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-startmat-replay: $*" >&2; exit 1; }
(( $# == 5 )) || die 'usage: benchmark-r14-startmat-replay.sh R12 CHECK_BINARY ARM_DIR NEW_DIR CPU'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
prior=$(realpath -e -- "$1")/startmat
checker=$(realpath -e -- "$2")
src=$(realpath -e -- "$3")
taskset -pc "$5" "$BASHPID" >/dev/null
run=$src/run
file=$run/RESULT.json
bin=$prior/larch3
source_file=$prior/founders/source.pb
digest() { sha256sum < "$1" | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
object() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
[[ $(digest "$source_file") == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 &&
   $(digest "$bin") == 113cce87f9998f6039eeda7f8f07d61c6b8648e18176eab561e323dae09e1b69 &&
   $(digest "$prior/lower.checked.json") == 93d8215c9407a69bb7401131bb41e59c69a43173f0aca1e430603ed08356b5b4 &&
   $(digest "$prior/founders/search/LEDGER.jsonl") == 233cc8a3da56216bb92dd2359696a660bf062284cb9c9232c93bfa048a04671f &&
   $(digest "$run/source.pb") == cf40275bfa8f934d32fd5f4847e0b7668a55f40e9d013d13756b24d0fcffbefc ]] ||
    die 'unexpected R12 source, replay, ledger or input'
(cd "$src" && sha256sum --quiet -c SHA256SUMS)
cmp -- "$src/upstream-leader.jsonl" <(grep -F '"leader":true' "$prior/founders/search/LEDGER.jsonl")
[[ $(fields "$src/upstream-leader.jsonl" 'TOTAL actual_UA drift_completed') == "$(tab 59531 2 0)" ]] ||
    die 'wrong parent'
read -r arm cpu seconds cap rounds extra < "$src/caps.tsv"
case $arm in
    single|diverse|all) [[ $extra == 0 ]] || die 'unexpected diagnostics' ;;
    live) [[ $extra == 8000000000 ]] || die 'wrong diagnostic budget' ;;
    *) die 'unknown arm' ;;
esac
[[ $seconds == 3600 && $cap == 30000000000 && $rounds == 6 ]] || die 'wrong paired budget'
read -r wall user system < "$src/time"
cpu_time=$(awk -v u="$user" -v s="$system" 'BEGIN{if(u+s>3600.01)exit 1;printf "%.3f",u+s}')
[[ $(object "$file" settings | fields - 'refine seconds memory_mib threads donors guide_sites tbr_passes spr_seconds') == \
   "$(tab true "$seconds" 8192 1 0 0 0 0)" ]] || die 'unexpected optimizer settings'
[[ $(object "$file" founders | fields - 'round_limit') == "$rounds" ]] || die 'round limit differs'
ref=$(fields "$prior/lower.checked.json" 'verified lower_bound observations_sha256 reference_sha256')
read -r verified lower obs reference <<< "$ref"
[[ $verified == true && $lower == 52783 ]] || die 'wrong historical evidence'
top=$(fields "$file" 'upper_bound actual_UA profile_work stop observations_sha256 reference_sha256')
read -r tree ua intake stop tree_obs tree_ref <<< "$top"
[[ $obs == "$tree_obs" && $reference == "$tree_ref" ]] || die 'incompatible identities'
trajectory=$(object "$file" trajectory | fields - 'arm work_limit work audit_work audited drift_eligible leader_drift process_cpu_ns')
read -r mode limit work audit audited eligible pulses cpu_ns <<< "$trajectory"
[[ $mode == "$arm" && $limit == "$cap" && $eligible == false && $pulses == 0 ]] || die 'invalid trajectory'
(( work<=24000000000 && audit<=6000000000 )) || die 'work limit exceeded'
clades=$(tab - - -)
partitions=$(tab - - -)
census() {
    local unit=$1 n p r
    read -r n p r <<< "$(object "$file" trajectory | fields - "novel_$unit productive_$unit retained_$unit")"
    [[ -n $r ]] && (( r<=p && p<=n )) || die "bad $unit census"
    tab "$n" "$p" "$r"
}
if [[ $audited == true ]]; then
    clades=$(census clades)
    if [[ $arm == live ]]; then partitions=$(census partitions); fi
fi
mkdir -- "$4"
out=$(realpath -e -- "$4")
sha256sum -- "$bin" "$checker" "$source_file" "$file" "$prior/lower.checked.json" "$src/SHA256SUMS" > "$out/inputs.sha256"
object "$file" founders > "$out/events.jsonl"
diagnostic=0
if [[ $arm == live ]]; then
    diagnostic=$(object "$file" ablation | fields - work)
    object "$file" ablation >> "$out/events.jsonl"
fi
awk -v arm="$arm" -v start=59531 -v audited="$audited" -v upper="$tree" -v actual="$ua" \
    -v work="$work" -v extra="$extra" -v paths="$out/paths.tsv" -v omissions="$out/omissions.tsv" \
    -f "$here/benchmark-r14-startmat-events.awk" "$out/events.jsonl" > "$out/lineage.tsv"
paths=()
while IFS=$'\t' read -r name path score expected_ua; do
    paths+=("$run/$path")
    tab "$name" "$path" "$score" "$expected_ua" "$(digest "$run/$path")" >> "$out/literals.tsv"
done < "$out/paths.tsv"
sha256sum -- "${paths[@]}" >> "$out/inputs.sha256"
PATH=/nonexistent "$checker" "$source_file" "${paths[@]}" > "$out/profiles.tsv"
semantic=$(object "$file" best_checked | fields - literal_sha256)
awk -F '\t' -v obs="$obs" -v ref="$reference" -v hash="$semantic" '
    NR==FNR {score[NR]=$3; ua[NR]=$4; n=NR; next}
    NF!=8 || $1!=FNR-1 || $2!=score[FNR] || $3!=ua[FNR] || $5!=obs || $6!=ref || length($7)!=64 || length($8)!=64 {bad=1}
    END{if(bad || n!=FNR || $7!=hash)exit 1}' "$out/literals.tsv" "$out/profiles.tsv" || die 'profile replay mismatch'
budget=(--verify-work 120000000000 --seconds 600 --memory-mib 4096)
pin=$out/proof
cmd=("$bin" certify --source "$source_file" --witness "$run/witness.pb" --out "$pin" --no-improve
     --work 600000000 "${budget[@]}")
printf '%q ' env PATH=/nonexistent "${cmd[@]}" > "$out/pin.cmd"
echo >> "$out/pin.cmd"
rc=0
PATH=/nonexistent "${cmd[@]}" > "$out/pin.json" 2> "$out/pin.err" || rc=$?
[[ $rc == 0 || $rc == 3 ]] || die "could not pin $arm"
cmp -- "$source_file" "$pin/source.pb"
cmp -- "$run/witness.pb" "$pin/witness.pb"
PATH=/nonexistent "$bin" verify --certificate "$pin" "${budget[@]}" > "$out/checked.json"
checked=$(fields "$out/checked.json" 'verified upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 witness_sha256 proof_sha256')
literal=$(digest "$run/witness.pb")
[[ $checked == "$(tab true "$tree" "$ua" "$obs" "$reference" "$(digest "$source_file")" "$literal" "$(digest "$pin/proof.txt")")" ]] ||
    die 'certificate replay mismatch'
tab arm tree ua gain gap stop wall_s cpu_s process_cpu_ns search_work audit_work intake_work diagnostic_work \
    novel_clades productive_clades retained_clades novel_partitions productive_partitions retained_partitions witness_sha256 > "$out/summary.tsv"
tab "$arm" "$tree" "$ua" "$((59531-tree))" "$((tree-lower))" "$stop" "$wall" "$cpu_time" "$cpu_ns" \
    "$work" "$audit" "$intake" "$diagnostic" "$clades" "$partitions" "$literal" >> "$out/summary.tsv"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
cat "$out/summary.tsv"
