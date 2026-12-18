#!/usr/bin/env bash
# Compare outcomes and physical supports after sealing the searches.
set -euo pipefail
export LC_ALL=C
[[ $# == 5 ]] || { echo "usage: [CPU=0] $0 BINARY R16_ARCHIVE R15_ARCHIVE PANEL NEW_DIR" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
binary=$(realpath -e "$1")
r16=$(realpath -e "$2")
checker=$r16/integration/larch3
history=$(realpath -e "$3/operands/checked/operands.tsv")
panel=$(realpath -e "$4")
seed="$r16/projections/compact-repeat-long-stagger/run"
cpu=${CPU:-0}
mkdir "$5"
out=$(realpath -e "$5")
mkdir "$out/replay" "$out/support"
digest() { sha256sum "$1" | cut -d' ' -f1; }
keys() { gawk -v keys="$1" -f "$here/bench-json.awk" "$2"; }
object() { gawk -v name="$1" -f "$here/benchmark-banks.object.awk" "$2" >"$3"; }
matches() { cmp <(cut -d' ' -f1 "$1") <(sha256sum "${@:2}" | cut -d' ' -f1); }
tab() { local IFS=$'\t'; echo "$*"; }
[[ $(digest "$checker") == 775144fe6fa1706b0b6ca9489e3168792bb62e4c580d0bc5e48429c0d4472ec1 &&
   $(digest "$seed/source.pb") == 8119df47786d2768eb7de5e3050143c7f0d42d65d01a3340a751ec418658ef2e &&
   $(digest "$history") == 02e4b4aa308041cf73c00dca1eeaa226f92615d8a660ec6c83c07e157d9a4c7b ]]
read -r parent_proof parent_state < <(awk '$1=="compact-repeat-long-stagger"{print $21,$22}' "$here/R16-projections.tsv")
[[ $(digest "$seed/proof.txt") == "$parent_proof" && $(digest "$seed/discovery.bin") == "$parent_state" ]]
matches "$panel/inputs.sha256" "$binary" "$seed"/{source.pb,proof.txt,discovery.bin}
support() {
  local file=$2/discovery.bin
  [[ $(head -c8 "$file") =~ ^L3DISC0[12]$ &&
     $(head -c-32 "$file" | sha256sum | cut -d' ' -f1) == "$(tail -c32 "$file" | od -An -v -tx1 | tr -d ' \n')" ]]
  od --endian=little -An -v -tu8 -w8 "$file" |
    gawk -f "$here/benchmark-r16-projection-support.awk" "$2/proof.txt" - |
    sort >"$out/support/$1"
}
support seed "$seed"
identity="verified proof_version lower_bound upper_bound observations_sha256 reference_sha256 source_sha256 proof_sha256"
fields="starter_lower lower_bound work verify_work peak_bytes elapsed_ns"
discovery="start_pass passes startup_rows state_rows solves startup_work first_round_work first_round_lower first_pack_n first_pack_d second_round_work second_round_lower last_pack_n last_pack_d"
widths="reserve cursor_set cursor period reserved_parents reserve_candidates reserve_work reserve_unpaid calls kept_all"
table="$out/R17-projections.tsv"
tab arm $fields $discovery $widths replay_work path_work proof_sha256 state_sha256 >"$table"
compare="$out/R17-projections-support.tsv"
tab arm all paid unpaid_interacting converted new new_paid shared_plain paid_shared_plain historical paid627 critical_present critical_paid delayed_paid >"$compare"
prefix=0
for arm in plain history slack paid periodic split carry reset; do
  dir="$panel/$arm"
  source="$seed"
  before=0 rounds=8 start=16 reserve=0 cursor=0 explicit=false period=0
  case "$arm" in
    history) reserve=2 ;;
    slack) reserve=3 ;;
    paid) reserve=1 ;;
    periodic) explicit=true cursor=16 period=4 ;;
    split) rounds=4 ;;
    carry|reset)
      source=$panel/split/run
      rounds=4 start=20 before=$prefix explicit=true cursor=20
      if [[ $arm == reset ]]; then cursor=16; fi ;;
  esac
  cap=$((6000000000*rounds))
  [[ $(cat "$dir/status") == 3 ]]
  (cd "$dir" && sha256sum --quiet -c outputs.sha256)
  matches "$dir/parent.sha256" "$source"/{source.pb,proof.txt,discovery.bin}
  cmp "$source/source.pb" "$dir/run/source.pb"
  grep -Fq -- "--work $cap --verify-work 120000000000 --seconds $((rounds*200)) --memory-mib 4096 --operands --stagger-widths --pilot-rounds $rounds " "$dir/command"
  j="$dir/result.json"
  cmp "$j" "$dir/run/RESULT.json"
  checked="$out/replay/$arm.json"
  taskset -c "$cpu" env PATH=/nonexistent "$checker" verify --source "$dir/run/source.pb" \
      --proof "$dir/run/proof.txt" --verify-work 120000000000 --seconds 600 --memory-mib 4096 >"$checked"
  [[ $(keys "$identity" "$j") == "$(keys "$identity" "$checked")" &&
     $(keys 'verified upper_bound' "$checked") == $'true\t629' &&
     $(keys 'prior_proof_sha256' "$j") == "$(digest "$source/proof.txt")" &&
     $(keys 'proof_sha256' "$j") == "$(digest "$dir/run/proof.txt")" ]]
  d="$out/$arm.discovery"
  w="$out/$arm.widths"
  object discovery "$j" "$d"
  object widths "$d" "$w"
  [[ $(keys 'restored interrupted_round branch_work start_pass passes' "$d") == "$(tab true false 0 "$start" "$rounds")" &&
     $(keys 'staggered reserve cursor_set cursor period calls' "$w") == "$(tab true "$reserve" "$explicit" "$cursor" "$period" "$rounds")" ]]
  read -r cost verify <<<"$(keys 'work verify_work' "$j")"
  read -r slots unpaid ranking <<<"$(keys 'reserved_parents reserve_unpaid reserve_work' "$w")"
  (( cost <= cap && verify <= 120000000000 && slots <= 6*rounds &&
     (reserve ? slots && ranking : !slots && !ranking) && unpaid == (reserve>1 ? slots : 0) ))
  if (( start == 16 )); then
    # Check that the retained receipt carries the first crossing itself.
    # Reduce the values before comparison to avoid an inexact product.
    read -r n den lb <<<"$(keys 'first_pack_n first_pack_d first_round_lower' "$d")"
    gawk -v n="$n" -v den="$den" -v lb="$lb" '
      function gcd(x,y){return y ? gcd(y,x%y) : x}
      NR==1{
        for(i=3;i<=NF;i++){split($i,p,"="); h[p[1]]=p[2]}
        a=h["hybrid_numerator"]; b=h["hybrid_denominator"]
        if(!a || !b || !den || lb<=616 || lb!=h["lower_bound"] ||
           a/gcd(a,b)!=n/gcd(n,den) || b/gcd(a,b)!=den/gcd(n,den))exit 1
        exit
      }' "$dir/run/proof.txt"
  else
    cmp "$source/proof.txt" "$dir/run/proof.txt"
  fi
  path=$((before+cost+verify))
  if [[ $arm == split ]]; then prefix=$path; fi
  tab "$arm" "$(keys "$fields" "$j")" "$(keys "$discovery" "$d")" "$(keys "$widths" "$w")" \
     "$(keys work "$checked")" "$path" "$(digest "$dir/run/proof.txt")" "$(digest "$dir/run/discovery.bin")" >>"$table"
  support "$arm" "$dir/run"
  gawk -v arm="$arm" '
    BEGIN{OFS="\t"}
    ARGIND==1 {if($1=="historical"){hist[$2]=1; if($5>0)targets[$2]=1};next}
    ARGIND==2 {seed[$1]=1; if($3 && !$4) prior[$1]=1;next}
    ARGIND==3 {plain[$1]=$4;next}
    ARGIND==4 {if($4==1)critical[$NF]=1; if($2==1804)delayed=$NF;next}
    {
      n++; paid+=$4
      if($4 && ($1 in prior))converted++
      if(!($1 in seed)){new++; new_paid+=$4}
      if($1 in plain){shared++; if($4 && plain[$1])both++}
      if($1 in hist)old++
      if($1 in targets)hits++
      if($1 in critical){found++; active+=$4}
      if($1==delayed)later=$4
    }
    END {
      if(length(hist)!=1620 || length(targets)!=92 || !n || !length(prior) ||
         length(critical)!=6 || !(delayed in prior)) exit 1
      print arm,n,paid,length(prior),converted+0,new+0,new_paid+0,shared+0,both+0,old+0,hits+0,found+0,active+0,later+0
    }' "$history" "$out/support/seed" "$out/support/plain" "$here/R16-projections-timeline.tsv" "$out/support/$arm" >>"$compare"
done
cat "$table" "$compare"
