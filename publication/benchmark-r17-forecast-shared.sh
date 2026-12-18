#!/usr/bin/env bash
# Post-hoc diagnostic. Can a single memory preserve all distinct sibling
# receipts? Verify the compulsory union and the union of minimizing choices.
set -euo pipefail
export LC_ALL=C
(( $# == 4 )) || { echo 'usage: shared CHECKER CPU AUDITS_ROOT NEW_DIR' >&2; exit 1; }
checker=$(realpath -e -- "$1")
taskset -cp "$2" $$ >/dev/null
root=$(realpath -e -- "$3")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
mkdir -- "$4"
cd -- "$4"
tab(){ local IFS=$'\t'; printf '%s\n' "$*"; }
sha(){ sha256sum <"$1"|cut -d' ' -f1; }
oracle=$root/oracle17
prefix=$root/r16/repeat-stagger-16
roster=$root/roster17.tsv
(cd "$oracle" && sha256sum --quiet -c SHA256SUMS)
(cd "$prefix" && sha256sum --quiet -c frozen.sha256)
sha256sum -- "$checker" "$roster" "$oracle/SHA256SUMS" "$prefix/frozen.sha256" \
   "$here"/benchmark-r17-forecast-{shared.sh,lose.awk} "$here"/bench-json.awk >inputs.sha256
tab trial rule active extra before after lost_n denominator charge_n proof >shared.tsv
tab key compulsory method rank_dormant >ranks.tsv
awk '$3{print $1}' "$prefix/before.tsv" >active.txt
for mode in compulsory picked;do
   gawk -v m="$mode" 'NR>1 && (m=="compulsory"?$8:$9){print $2}' "$oracle/ingredients.tsv"|sort -u >"$mode.txt"
   cat active.txt "$mode.txt" >"$mode.slate"
done
k=$(wc -l <compulsory.txt)
[[ $((k+1)) == "$(wc -l <picked.txt)" && -z $(comm -23 compulsory.txt picked.txt) ]]
while read -r key;do
   compulsory=0
   if grep -Fqx "$key" compulsory.txt;then compulsory=1;fi
   for f in "$prefix"/384-*.tsv;do
      method=${f##*/384-}
      rank=$(awk -v key="$key" -v n="$(wc -l <active.txt)" '$1==key{pos=FNR-n} END{print pos?pos:"NA"}' "$f")
      tab "$key" "$compulsory" "${method%.tsv}" "$rank" >>ranks.tsv
   done
done <picked.txt
failures=0
while read -r trial plan target;do
   [[ $plan == "$prefix" ]] || continue
   [[ $(sha "$target/proof.txt") == "$(awk -v t="$trial" '$1==t{print $14}' "$root/audit17/trials.tsv")" ]]
   sha256sum -- "$target"/{source.pb,proof.txt} >>inputs.sha256
   for mode in compulsory picked;do
      candidate="$trial-$mode.proof"
      raw=$(gawk -v candidate="$candidate" -v mode=all -f "$here/benchmark-r17-forecast-lose.awk" \
         "$prefix/before.tsv" "$mode.slate" "$target/proof.txt")
      after=$(cut -f11 <<< "$raw")
      before=$(cut -f10 <<< "$raw")
      hash=$(sha "$candidate")
      if [[ ! -s $hash.json ]];then
         env PATH=/nonexistent "$checker" verify --source "$target/source.pb" --proof "$candidate" \
           --verify-work 1000000000 --memory-mib 4096 --seconds 120 >"$hash.json"
      fi
      [[ $(awk -v keys='verified lower_bound upper_bound proof_sha256 source_sha256' -f "$here/bench-json.awk" "$hash.json") == \
       "$(tab true "$after" 629 "$hash" "$(sha "$target/source.pb")")" ]]
      if ((after<before));then
         [[ $mode == compulsory ]]
         failures=$((failures+1))
      fi
      tab "$trial" "$mode" "$(wc -l <active.txt)" "$(wc -l <"$mode.txt")" "$before" "$after" \
         "$(cut -f7 <<< "$raw")" "$(cut -f9 <<< "$raw")" "$(cut -f8 <<< "$raw")" "$hash" >>shared.tsv
   done
done <"$roster"
(( failures>0 ))
sha256sum --quiet -c inputs.sha256
sha256sum -- inputs.sha256 *.tsv *.proof *.slate *.txt *.json >SHA256SUMS
