#!/usr/bin/env bash
# Verify one saved proof per distinct ablation. A changed sidecar, source
# or answer breaks the chain. Dynamic trial outcomes never enter plan().
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo 'usage: score RESERVE CHECKER CPU ROSTER NEW_DIR' >&2; exit 1; }
bin=$(realpath -e -- "$1")
checker=$(realpath -e -- "$2")
taskset -cp "$3" $$ >/dev/null
roster=$(realpath -e -- "$4")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
mkdir -- "$5"
out=$(realpath -e -- "$5")
cd -- "$out"
mkdir proofs
sha256sum -- "$bin" "$checker" "$roster" "$here"/benchmark-r17-forecast-{score.sh,lose.awk} "$here"/bench-json.awk >inputs.sha256
fields(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
sha(){ sha256sum <"$1"|cut -d' ' -f1; }
tab(){ local IFS=$'\t'; printf '%s\n' "$*"; }
replay(){
   local proof=$1 bound=$2 digest key
   digest=$(sha "$proof")
   key=proofs/$digest
   if [[ ! -s $key.json ]];then
       cp -- "$proof" "$key.txt"
       env PATH=/nonexistent "$checker" verify --source source.pb --proof "$key.txt" \
          --verify-work 1000000000 --memory-mib 4096 --seconds 120 >"$key.json"
   fi
   [[ $(fields "$key.json" 'verified lower_bound upper_bound proof_sha256 source_sha256') == \
       "$(tab true "$bound" 629 "$digest" "$source")" ]] || return 1
   printf '%s\n' "$digest"
}
tab trial method slots retained payload_bytes from_pass to_pass from_bound to_bound supports target_supports target_paid new_paid dormant_paid hits first first_hits joined joined_hits raised >scores.tsv
tab trial mode method slots forgotten raised pairs triples substitutions before_n lost_n after_n d before_bound after_bound largest_row largest_loss decisive removed_rows carry proof >ablations.tsv
tab trial prefix_pass target_pass supports active prices modes energy prior_lower lower excess_work previous_work total_work proof >trials.tsv
while IFS=$'\t' read -r name plan target;do
   [[ $name =~ ^[a-z0-9-]+$ && ! -e $name.tsv ]]
   (cd "$plan";sha256sum --quiet -c frozen.sha256 prefix.sha256)
   prev=$(tail -1 "$plan/prefix.txt")
   cmp "$prev/source.pb" "$target/source.pb"
   if [[ ! -s source.pb ]];then cp "$prev/source.pb" source.pb;source=$(sha source.pb);fi
   cmp source.pb "$target/source.pb"
   file=$target/discovery.bin
   [[ $(head -c-32 "$file"|sha256sum|cut -d' ' -f1) == "$(tail -c32 "$file"|od -An -v -tx1|tr -d ' \n')" ]]
   old=$(fields "$prev/RESULT.json" lower_bound)
   new=$(fields "$target/RESULT.json" lower_bound)
   [[ $(fields "$target/RESULT.json" 'verified starter_lower upper_bound proof_sha256 source_sha256 prior_proof_sha256') == \
      "$(tab true "$old" 629 "$(sha "$target/proof.txt")" "$source" "$(sha "$prev/proof.txt")")" ]]
   sha256sum "$plan/frozen.sha256" "$target"/{source.pb,RESULT.json,proof.txt,discovery.bin} >>inputs.sha256
   prior=0
   while read -r prefix; do
      read -r work verify <<<"$(fields "$prefix/RESULT.json" 'work verify_work')"
      prior=$((prior+work+verify))
   done < "$plan/prefix.txt"
   read -r work verify <<<"$(fields "$target/RESULT.json" 'work verify_work')"
   prefix_digest=$(replay "$prev/proof.txt" "$old")
   [[ $prefix_digest == "$(sha "$prev/proof.txt")" ]]
   receipt=$(replay "$target/proof.txt" "$new")
   (cd -- "$plan"; "$bin" score "$name" "$prev" "$target") >"$name.tsv"
   cat "$name.tsv" >>scores.tsv
   read -r _ from supports active prices rank energy < <(tail -1 "$plan/features.tsv")
   to=$(awk 'NR==1{print $7}' "$name.tsv")
   tab "$name" "$from" "$to" "$supports" "$active" "$prices" "$rank" "$energy" "$old" "$new" \
     "$((work+verify))" "$prior" "$((prior+work+verify))" "$receipt" >>trials.tsv
   if ((new<=old));then continue;fi
   while read -r trial arm cap rest;do
      for mode in all participant;do
        raw=$(gawk -v candidate="$out/candidate.tmp" -v mode="$mode" -f "$here/benchmark-r17-forecast-lose.awk" \
           "$plan/before.tsv" "$plan/$cap-$arm.tsv" "$target/proof.txt")
        bound=$(cut -f11 <<< "$raw")
        digest=$(replay "$out/candidate.tmp" "$bound")
        printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$trial" "$mode" "$arm" "$cap" "$raw" \
          "$((bound>old?bound:old))" "$digest" >>ablations.tsv
      done
   done < "$name.tsv"
done <"$roster"
[[ -s source.pb ]]
sha256sum --quiet -c inputs.sha256
sha256sum -- inputs.sha256 source.pb *.tsv proofs/* >SHA256SUMS
