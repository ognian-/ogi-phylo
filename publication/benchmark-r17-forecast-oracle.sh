#!/usr/bin/env bash
# Exact small post-hoc search, independently verified for every crossing.
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo 'usage: oracle CHECKER CPU TRIALS ROSTER NEW_DIR' >&2; exit 1; }
checker=$(realpath -e -- "$1")
taskset -cp "$2" $$ >/dev/null
trials=$(realpath -e -- "$3")
roster=$(realpath -e -- "$4")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
mkdir -- "$5"
cd -- "$5"
tab(){ local IFS=$'\t'; printf '%s\n' "$*"; }
sha(){ sha256sum <"$1"|cut -d' ' -f1; }
sha256sum -- "$checker" "$roster" "$trials" "$here"/benchmark-r17-forecast-{oracle.sh,oracle.awk,lose.awk} "$here"/bench-json.awk >inputs.sha256
tab trial bound active involved compulsory minimum total margin lost_n denominator candidate_n proof >minimum.tsv
tab trial key prior exposure margin leverage loss compulsory picked >ingredients.tsv
tab trial method slots compulsory hits >compulsory.tsv
while read -r name plan target;do
   [[ $name =~ ^[a-z0-9-]+$ && ! -e $name.tsv ]]
   record=$(awk -v name="$name" '$1==name{print $9,$10,$14}' "$trials")
   read -r prior bound hash <<<"$record"
   [[ -n $bound && $hash == "$(sha "$target/proof.txt")" ]]
   if ((bound<=prior)); then continue;fi
   (cd "$plan";sha256sum --quiet -c frozen.sha256 prefix.sha256)
   sha256sum -- "$plan/frozen.sha256" "$target"/{source.pb,proof.txt} >>inputs.sha256
   row=$(gawk -v trial="$name" -v bound="$bound" -v keep="$name.tsv" -v details=ingredients.tsv \
          -f "$here/benchmark-r17-forecast-oracle.awk" "$plan/before.tsv" "$target/proof.txt")
   raw=$(gawk -v candidate="$name.txt" -v mode=all -f "$here/benchmark-r17-forecast-lose.awk" \
          "$plan/before.tsv" "$name.tsv" "$target/proof.txt")
   [[ $(cut -f11 <<< "$raw") == "$bound" && $(cut -f7 <<< "$raw") == "$(cut -f9 <<< "$row")" ]]
   env PATH=/nonexistent "$checker" verify --source "$target/source.pb" --proof "$name.txt" \
       --verify-work 1000000000 --memory-mib 4096 --seconds 120 >"$name.json"
   digest=$(sha "$name.txt")
   [[ $(awk -v keys='verified lower_bound upper_bound proof_sha256 source_sha256' -f "$here/bench-json.awk" "$name.json") == \
       "$(tab true "$bound" 629 "$digest" "$(sha "$target/source.pb")")" ]]
   printf '%s\t%s\t%s\t%s\n' "$row" "$(cut -f9 <<< "$raw")" "$(cut -f8 <<< "$raw")" "$digest" >>minimum.tsv
   for file in "$plan"/{256,384}-*.tsv;do
      method=${file##*/}
      slots=${method%%-*}
      method=${method#*-}
      gawk -v name="$name" -v method="${method%.tsv}" -v cap="$slots" \
        'ARGIND==1 && $1==name && $8 {x[$2]=1} ARGIND==2 && $1 in x {hit++}
         END{OFS="\t";print name,method,cap,length(x),hit+0}' ingredients.tsv "$file" >>compulsory.tsv
   done
done <"$roster"
sha256sum --quiet -c inputs.sha256
sha256sum -- inputs.sha256 *.tsv *.txt *.json >SHA256SUMS
