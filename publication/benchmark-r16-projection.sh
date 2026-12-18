#!/usr/bin/env bash
# Generate the d10 panel in a new directory, or audit PANEL without rerunning search.
set -euo pipefail
export LC_ALL=C
[[ $# == 3 ]] || { echo "usage: [CPU=0] [PANEL=archive] [HORIZON=16|32|48|64|80] $0 R16_BINARY R15_ARCHIVE NEW_DIR" >&2; exit 2; }
horizon=${HORIZON:-80}
[[ $horizon =~ ^(16|32|48|64|80)$ ]] || exit 2
here=$(cd "$(dirname "$0")" && pwd)
binary=$(realpath -e "$1")
r15=$(realpath -e "$2")
checker="$r15/final/build/larch3"
mkdir "$3"
out=$(realpath -e "$3")
panel=$(realpath -e "${PANEL:-$out}")
cpu=${CPU:-0}
mkdir "$out/replay" "$out/support" "$out/bonus"
digest() { sha256sum "$1" | cut -d' ' -f1; }
triplet() { (cd "$1" && sha256sum source.pb proof.txt discovery.bin) | sha256sum | cut -d' ' -f1; }
[[ $(digest "$checker") == 14a4e98171742637db43e7c7d7cef3e0243767f513e2c93cc8a85779a2b5676e ]]
sha256sum "$binary" "$checker" >"$out/binaries"
for seed in held prefix compact-new compact-repeat; do
  [[ $(triplet "$r15/d10/main/$seed/seed") == "$(awk -v s="$seed" '$1==s{print $2}' "$here/R15-operands-inputs.tsv")" ]]
done
limits=(--verify-work 120000000000 --seconds 3600 --memory-mib 4096)
case_run() {
  local name=$1 source=$2 work=$3
  shift 3
  local dir="$panel/$name" prior status=0
  prior=$(digest "$source/proof.txt")
  local cmd=(taskset -c "$cpu" env PATH=/nonexistent "$binary" certify --resume "$source" --out "$dir/run" --work "$work" "${limits[@]}" "$@")
  if [[ -z ${PANEL:-} ]]; then
    mkdir "$dir"
    printf '%q ' "${cmd[@]}" >"$dir/command"
    printf '\n' >>"$dir/command"
    "${cmd[@]}" >"$dir/result.json" 2>"$dir/log" || status=$?
    echo "$status" >"$dir/status"
  fi
  [[ $(cat "$dir/status") == 3 ]]
  grep -Fq -- "--work $work ${limits[*]} $* " "$dir/command"
  [[ -s "$dir/run/discovery.bin" ]]
  cmp "$dir/result.json" "$dir/run/RESULT.json"
  cmp "$dir/run/source.pb" "$source/source.pb"
  taskset -c "$cpu" env PATH=/nonexistent "$checker" verify --source "$dir/run/source.pb" \
      --proof "$dir/run/proof.txt" "${limits[@]}" >"$out/replay/$name.json"
  gawk -v name="$name" -v cap="$work" -v prior="$prior" -v sha="$(digest "$dir/run/proof.txt")" \
       -v checkpoint="$(digest "$dir/run/discovery.bin")" -v out="$out" -f "$here/benchmark-r16-projection-collect.awk" \
       "$dir/result.json" "$out/replay/$name.json" "$dir/run/proof.txt"
}
for seed in held prefix compact-new compact-repeat; do
  case_run "$seed-paid" "$r15/d10/main/$seed/seed" 2000000000 --paid-projections --branch-percent 100
done
for seed in compact-new compact-repeat; do
  case_run "$seed-ordinary" "$r15/d10/main/$seed/seed" 2000000000 --branch-percent 100
  for policy in fixed stagger; do
    flags=(--operands)
    if [[ $policy == stagger ]]; then flags+=(--stagger-widths); fi
    case_run "$seed-$policy" "$panel/$seed-paid/run" 16000000000 "${flags[@]}" --pilot-rounds 3
    case_run "$seed-long-$policy" "$panel/$seed-paid/run" 48000000000 "${flags[@]}" --pilot-rounds 16
    case_run "$seed-long-$policy-reprice" "$panel/$seed-long-$policy/run" 2000000000 --paid-projections --branch-percent 100
  done
  if ((horizon >= 32)); then
    case_run "$seed-tail-fixed" "$panel/$seed-long-fixed/run" 48000000000 --operands --pilot-rounds 16
    case_run "$seed-tail" "$panel/$seed-long-stagger/run" 48000000000 --operands --stagger-widths --pilot-rounds 16
  fi
  if ((horizon >= 48)); then
    case_run "$seed-explore-fixed" "$panel/$seed-tail-fixed/run" 48000000000 --operands --pilot-rounds 16
    case_run "$seed-explore" "$panel/$seed-tail/run" 48000000000 --operands --stagger-widths --pilot-rounds 16
  fi
done
if ((horizon >= 64)); then
  case_run compact-repeat-r64 "$panel/compact-repeat-explore/run" 48000000000 --operands --stagger-widths --pilot-rounds 16
fi
if ((horizon >= 80)); then
  case_run compact-repeat-r80 "$panel/compact-repeat-r64/run" 48000000000 --operands --stagger-widths --pilot-rounds 16
fi

# Test direct interaction bonuses at exactly the same physical site load.
# An unchanged control goes through the same independent verifier.
printf 'arm\tsupports\tpairs\ttriples\tindependent_rows\tbefore_n\tremoved_n\tafter_n\tdenominator\tbefore_lower\tafter_lower\tlargest_row\tlargest_n\tsingle_crossings\tproof_sha256\n' >"$out/R16-projections-bonus.tsv"
bonus_test() {
  local seed=$1 name=$2 other=$3 only=${4:-} arm=$2${4:+-row-$4}
  local candidate="$out/bonus/$arm.txt" json="$out/bonus/$arm.json" list=""
  local source="$panel/$name/run" row sha ord
  if [[ $arm == compact-repeat-explore ]]; then list="$out/bonus/$arm.ids"; fi
  row=$(gawk -v candidate="$candidate" -v list="$list" -v only="$only" -f "$here/benchmark-r16-projection-bonus.awk" \
      "$out/support/$seed-paid" "$out/support/$other" "$source/proof.txt")
  taskset -c "$cpu" env PATH=/nonexistent "$checker" verify --source "$source/source.pb" \
      --proof "$candidate" "${limits[@]}" >"$json"
  sha=$(digest "$candidate")
  grep -Fq '"status":"verified"' "$json"
  grep -Fq "\"proof_sha256\":\"$sha\"" "$json"
  grep -Fq "\"lower_bound\":$(cut -f10 <<<"$row")," "$json"
  printf '%s\t%s\t%s\n' "$arm" "$row" "$sha" >>"$out/R16-projections-bonus.tsv"
  if [[ -s $list ]]; then
    while read -r ord; do bonus_test "$seed" "$name" "$other" "$ord"; done <"$list"
  fi
}
# Only after all searches and replays are over, score site support overlap.
history="$r15/operands/checked/operands.tsv"
[[ $(digest "$history") == 02e4b4aa308041cf73c00dca1eeaa226f92615d8a660ec6c83c07e157d9a4c7b ]]
for seed in compact-new compact-repeat; do
  stages=(paid fixed stagger long-fixed long-stagger)
  if ((horizon >= 32)); then stages+=(tail-fixed tail); fi
  if ((horizon >= 48)); then stages+=(explore-fixed explore); fi
  if [[ $seed == compact-repeat ]]; then
    if ((horizon >= 64)); then stages+=(r64); fi
    if ((horizon >= 80)); then stages+=(r80); fi
  fi
  for stage in "${stages[@]}"; do
    run="$panel/$seed-$stage/run"
    file="$run/discovery.bin"
    [[ $(head -c8 "$file") =~ ^L3DISC0[12]$ ]]
    [[ $(head -c-32 "$file" | sha256sum | cut -d' ' -f1) == "$(tail -c32 "$file" | od -An -v -tx1 | tr -d ' \n')" ]]
    od --endian=little -An -v -tu8 -w8 "$file" |
      gawk -f "$here/benchmark-r16-projection-support.awk" "$run/proof.txt" - |
      sort >"$out/support/$seed-$stage"
    # Independent extraction of the physical support set from the paid
    # closure should reproduce the count used by the native preflight.
    if [[ $stage == paid || $stage == long-* ]]; then
      key="$seed-$stage"
      if [[ $stage == long-* ]]; then key+=-reprice; fi
      expected=$(awk -v k="$key" '$1==k{print $5}' "$out/R16-projections-paid.tsv")
      [[ $(awk '{n+=$4}END{print n}' "$out/support/$seed-$stage") == "$expected" ]]
    fi
  done
  for rounds in 3 16 32 48; do
    ((rounds <= horizon)) || continue
    case $rounds in
      3) fixed=fixed; stagger=stagger ;;
      16) fixed=long-fixed; stagger=long-stagger ;;
      32) fixed=tail-fixed; stagger=tail ;;
      48) fixed=explore-fixed; stagger=explore ;;
    esac
    gawk -v seed="$seed" -v rounds="$rounds" -f "$here/benchmark-r16-projection-overlap.awk" \
      "$history" "$out/support/$seed-paid" "$out/support/$seed-$fixed" "$out/support/$seed-$stagger" \
      >>"$out/R16-projections-overlap.tsv"
    if ((rounds >= 16)); then
      bonus_test "$seed" "$seed-$fixed" "$seed-$stagger"
      bonus_test "$seed" "$seed-$stagger" "$seed-$fixed"
    fi
  done
done
if ((horizon >= 48)); then
  late=()
  if ((horizon >= 64)); then late+=("$out/support/compact-repeat-r64"); fi
  if ((horizon >= 80)); then late+=("$out/support/compact-repeat-r80"); fi
  gawk -f "$here/benchmark-r16-projection-timeline.awk" "$out/bonus/compact-repeat-explore.ids" \
      "$panel/compact-repeat-explore/run/proof.txt" \
      "$out"/support/compact-repeat-{paid,stagger,long-stagger,tail,explore,explore-fixed} \
      "${late[@]}" \
      >"$out/R16-projections-timeline.tsv"
fi
