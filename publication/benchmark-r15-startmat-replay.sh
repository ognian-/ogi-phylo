#!/usr/bin/env bash
# Open all events using R12, check observation identity, literal sums, lineage,
# and metering. The optional pin stage also issues an independent proof.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r15-startmat-replay: $*" >&2; exit 1; }
(( $# == 5 || $# == 6 )) || die 'usage: benchmark-r15-startmat-replay.sh R12 R14 SEARCH_DIR NEW_DIR CPU [pin]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
prior=$(realpath -e -- "$1")/startmat
checker=$(realpath -e -- "$2")/founder/checker/check
src=$(realpath -e -- "$3")
taskset -pc "$5" "$BASHPID" >/dev/null
run=$src/run
file=$run/RESULT.json
source_file=$prior/founders/source.pb
digest() { sha256sum < "$1" | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
object() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
[[ $(digest "$source_file") == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 &&
   $(digest "$checker") == 02d5bf285eb428e5fcfcda17c53683ef8cd5263d9f6ebc9624d8eb168abe1b16 &&
   $(digest "$prior/lower.checked.json") == 93d8215c9407a69bb7401131bb41e59c69a43173f0aca1e430603ed08356b5b4 ]] || die 'R12 source or checker differs'
(cd "$src" && sha256sum --quiet -c SHA256SUMS)
sha256sum --quiet -c "$src/inputs.sha256"
[[ $(digest "$run/source.pb") == "$(tail -1 "$src/inputs.sha256" | cut -d' ' -f1)" ]] || die 'wrong parent'
read -r arm cpu seconds cap rounds extra < "$src/caps.tsv"
[[ $extra == 0 && $seconds == 3600 && ( $arm == single || $arm == protected ) ]] || die 'wrong mode or budget'
read -r wall user system < "$src/time"
cpu_time=$(awk -v u="$user" -v s="$system" 'BEGIN{if(u+s>3600.01)exit 1;printf "%.3f",u+s}')
[[ $(object "$file" settings | fields - 'refine seconds memory_mib threads donors guide_sites tbr_passes spr_seconds') == \
   "$(tab true "$seconds" 8192 1 0 0 0 0)" ]] || die 'different settings'
[[ $(object "$file" founders | fields - 'round_limit') == "$rounds" ]] || die 'round limit differs'
ref=$(fields "$prior/lower.checked.json" 'verified lower_bound observations_sha256 reference_sha256')
read -r verified lower obs reference <<< "$ref"
[[ $verified == true && $lower == 52783 ]] || die 'historical floor differs'
top=$(fields "$file" 'upper_bound actual_UA profile_work stop observations_sha256 reference_sha256')
read -r tree ua intake stop tree_obs tree_ref <<< "$top"
[[ $obs == "$tree_obs" && $reference == "$tree_ref" ]] || die 'incompatible identities'
trajectory=$(object "$file" trajectory | fields - 'arm work_limit work audit_work audited drift_eligible leader_drift process_cpu_ns')
read -r mode limit work audit audited eligible pulses cpu_ns <<< "$trajectory"
[[ $mode == "$arm" && $limit == "$cap" && $eligible == false && $pulses == 0 ]] || die 'invalid trajectory'
(( work<=cap-cap/5 && audit<=cap/5 )) || die 'work limit exceeded'
mkdir -- "$4"
out=$(realpath -e -- "$4")
sha256sum -- "$checker" "$source_file" "$file" "$prior/lower.checked.json" "$src/SHA256SUMS" > "$out/inputs.sha256"
object "$file" founders > "$out/events.jsonl"
start=$(awk -F '"total":' '{split($2,v,","); print v[1]}' "$out/events.jsonl")
[[ $start =~ ^[0-9]+$ ]] || die 'missing input score'
awk -v arm="$arm" -v start="$start" -v audited="$audited" -v upper="$tree" -v actual="$ua" \
    -v work="$work" -v paths="$out/paths.tsv" -f "$here/benchmark-r14-startmat-events.awk" \
    "$out/events.jsonl" > "$out/lineage.tsv"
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
paste "$out/literals.tsv" "$out/profiles.tsv" | cut -f1,2,3,4,5,9,12,13 > "$out/checked.tsv"
literal=$(digest "$run/witness.pb")
if (( $# == 6 )); then
    [[ $6 == pin ]] || die 'unknown mode'
    "$here/benchmark-r15-startmat-pin.sh" "$1" "$src" "$out/proof-replay" "$5"
fi
tab run arm input tree ua gain gap stop wall_s cpu_s search_work audit_work intake_work witness_sha256 > "$out/summary.tsv"
tab "${src##*/}" "$arm" "$start" "$tree" "$ua" "$((start-tree))" "$((tree-lower))" "$stop" "$wall" "$cpu_time" \
    "$work" "$audit" "$intake" "$literal" >> "$out/summary.tsv"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
cat "$out/summary.tsv"
