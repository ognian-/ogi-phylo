#!/usr/bin/env bash
# Package the selected literal with the raw Startmat source in a fresh R12 CLI.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r15-startmat-pin: $*" >&2; exit 1; }
(( $# == 4 )) || die 'usage: benchmark-r15-startmat-pin.sh R12 SEARCH_DIR NEW_DIR CPU'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
prior=$(realpath -e -- "$1")/startmat
src=$(realpath -e -- "$2")
taskset -pc "$4" "$BASHPID" >/dev/null
run=$src/run
file=$run/RESULT.json
source_file=$prior/founders/source.pb
bin=$prior/larch3
digest() { sha256sum < "$1" | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
[[ $(digest "$source_file") == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 &&
   $(digest "$bin") == 113cce87f9998f6039eeda7f8f07d61c6b8648e18176eab561e323dae09e1b69 &&
   $(digest "$prior/lower.checked.json") == 93d8215c9407a69bb7401131bb41e59c69a43173f0aca1e430603ed08356b5b4 ]] || die 'wrong R12 data'
(cd "$src" && sha256sum --quiet -c SHA256SUMS)
read -r tree ua <<< "$(fields "$file" 'upper_bound actual_UA')"
read -r obs reference <<< "$(fields "$prior/lower.checked.json" 'observations_sha256 reference_sha256')"
mkdir -- "$3"
out=$(realpath -e -- "$3")
sha256sum -- "$bin" "$source_file" "$file" "$prior/lower.checked.json" "$src/SHA256SUMS" "$run/witness.pb" > "$out/inputs.sha256"
budget=(--verify-work 120000000000 --seconds 600 --memory-mib 4096)
pin=$out/proof
cmd=("$bin" certify --source "$source_file" --witness "$run/witness.pb" --out "$pin" --no-improve
     --work 600000000 "${budget[@]}")
printf '%q ' env PATH=/nonexistent "${cmd[@]}" > "$out/pin.cmd"
echo >> "$out/pin.cmd"
rc=0
PATH=/nonexistent "${cmd[@]}" > "$out/pin.json" 2> "$out/pin.err" || rc=$?
[[ $rc == 0 || $rc == 3 ]] || die 'could not pin witness'
cmp -- "$source_file" "$pin/source.pb"
cmp -- "$run/witness.pb" "$pin/witness.pb"
PATH=/nonexistent "$bin" verify --certificate "$pin" "${budget[@]}" > "$out/checked.json"
checked=$(fields "$out/checked.json" 'verified upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 witness_sha256 proof_sha256')
literal=$(digest "$run/witness.pb")
[[ $checked == "$(tab true "$tree" "$ua" "$obs" "$reference" "$(digest "$source_file")" "$literal" "$(digest "$pin/proof.txt")")" ]] ||
    die 'certificate replay mismatch'
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
echo "$checked"
