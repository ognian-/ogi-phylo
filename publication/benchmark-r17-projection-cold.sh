#!/usr/bin/env bash
# Only an observed native witness enters the opening. Use PANEL to
# independently replay an existing archive without generating new rows.
set -euo pipefail
export LC_ALL=C
[[ $# == 4 ]] || { echo "usage: [CPU=0] [PANEL=...] [TAIL=1] $0 BINARY R16_ARCHIVE WITNESS NEW_DIR" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
binary=$(realpath -e "$1")
checker=$(realpath -e "$2/integration/larch3")
witness=$(realpath -e "$3")
mkdir "$4"
out=$(realpath -e "$4")
panel=$(realpath -e "${PANEL:-$out}")
cpu=${CPU:-0}
digest() { sha256sum "$1" | cut -d' ' -f1; }
keys() { gawk -v keys="$1" -f "$here/bench-json.awk" "$2"; }
object() { gawk -v name="$1" -f "$here/benchmark-banks.object.awk" "$2" >"$3"; }
tab() { local IFS=$'\t'; echo "$*"; }
[[ $(digest "$checker") == 775144fe6fa1706b0b6ca9489e3168792bb62e4c580d0bc5e48429c0d4472ec1 &&
   $(digest "$witness") == 8119df47786d2768eb7de5e3050143c7f0d42d65d01a3340a751ec418658ef2e ]]
sha256sum "$binary" "$checker" "$witness" >"$out/inputs.sha256"
cmp <(cut -d' ' -f1 "$panel/inputs.sha256") <(cut -d' ' -f1 "$out/inputs.sha256")
table=$out/R17-projections-cold.tsv
identity="verified proof_version lower_bound upper_bound observations_sha256 reference_sha256 source_sha256 proof_sha256"
fields="starter_lower lower_bound proof_version work verify_work elapsed_ns"
discovery="restored start_pass passes state_rows last_pack_n last_pack_d branch_work"
tab arm parent cap $fields $discovery promoted before_n before_d after_n after_d path_work replay_work proof_sha256 state_sha256 >"$table"
total=0
run() {
  local name=$1 prior=$2 cap=$3
  local dir=$panel/$name rc=0 input=(--source "$witness")
  shift 3
  if [[ $prior != fresh ]]; then input=(--resume "$panel/$prior/run"); fi
  if [[ -z ${PANEL:-} ]]; then
    mkdir "$dir"
    local cmd=(taskset -c "$cpu" env PATH=/nonexistent "$binary" certify "${input[@]}" --out "$dir/run"
        --work "$cap" --verify-work 120000000000 --seconds 360 --memory-mib 4096 "$@")
    printf '%q ' "${cmd[@]}" >"$dir/command"
    printf '\n' >>"$dir/command"
    echo "Starting $name" >&2
    "${cmd[@]}" >"$dir/result.json" 2>"$dir/log" || rc=$?
    echo "$rc" >"$dir/status"
    [[ $rc == 3 ]] || { cat "$dir/log" >&2; exit 1; }
    (cd "$dir" && sha256sum command status result.json run/{proof.txt,discovery.bin,source.pb}) >"$dir/outputs.sha256"
  fi
  (cd "$dir" && sha256sum --quiet -c outputs.sha256)
  local j=$dir/result.json checked=$out/$name.replay d=$out/$name.discovery
  [[ $(cat "$dir/status") == 3 ]]
  cmp "$j" "$dir/run/RESULT.json"
  cmp "$witness" "$dir/run/source.pb"
  grep -Fq -- "--work $cap --verify-work 120000000000 --seconds 360 --memory-mib 4096 $* " "$dir/command"
  if [[ $prior == fresh ]]; then
    grep -Fq -- ' certify --source ' "$dir/command"
    [[ $(keys starter_work_limit "$j") == 2400000000 ]]
  else
    [[ $(keys prior_proof_sha256 "$j") == "$(digest "$panel/$prior/run/proof.txt")" ]]
  fi
  taskset -c "$cpu" env PATH=/nonexistent "$checker" verify --source "$witness" \
      --proof "$dir/run/proof.txt" --verify-work 120000000000 --seconds 360 --memory-mib 4096 >"$checked"
  [[ $(keys "$identity" "$j") == "$(keys "$identity" "$checked")" &&
     $(keys 'verified upper_bound' "$checked") == $'true\t629' &&
     $(keys proof_sha256 "$j") == "$(digest "$dir/run/proof.txt")" ]]
  object discovery "$j" "$d"
  local price=$'-\t-\t-\t-\t-' cost check
  if [[ $name == price* ]]; then
    object paid "$d" "$out/$name.paid"
    price=$(keys "promoted before_n before_d after_n after_d" "$out/$name.paid")
    keep=$prior
    if [[ $(keys promoted "$out/$name.paid") == true ]]; then keep=$name; fi
  fi
  read -r cost check <<<"$(keys 'work verify_work' "$j")"
  (( cost <= cap && check <= 120000000000 ))
  total=$((total+cost+check))
  tab "$name" "$prior" "$cap" "$(keys "$fields" "$j")" "$(keys "$discovery" "$d")" \
      "$price" "$total" "$(keys work "$checked")" "$(digest "$dir/run/proof.txt")" \
      "$(digest "$dir/run/discovery.bin")" | tee -a "$table"
}
run harvest fresh 12000000000 --starter-work 2400000000 --probe harvest --branch-percent 0
run operands harvest 20000000000 --branch-bank compact --branch-percent 40 --early-challenger --operands
run price operands 2000000000 --paid-projections --branch-percent 100
# Retain the full operand bank on a rejected preflight. Charge its cost.
run growth "$keep" 48000000000 --operands --stagger-widths --pilot-rounds 16
run price2 growth 2000000000 --paid-projections --branch-percent 100
# The exploratory tail was chosen after seeing a charge within 0.025
# of the next integer. Measure two more rounds before the next price.
run growth2 "$keep" 48000000000 --operands --stagger-widths --pilot-rounds 2
run price3 growth2 2000000000 --paid-projections --branch-percent 100
# The original tail lost its host reservation before publication.
if [[ ${TAIL:-0} == 1 ]]; then
  run growth3 "$keep" 48000000000 --operands --stagger-widths --pilot-rounds 16
  run price4 growth3 2000000000 --paid-projections --branch-percent 100
fi
