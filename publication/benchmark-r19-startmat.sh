#!/usr/bin/env bash
# One controlled Startmat trial. Save every attempted command and exit status.
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo "usage: $0 RESULTS OUT CPU TRIAL {exchange|direct|continue|union}" >&2; exit 1; }
A=$(realpath -e -- "$1")
mkdir -p "$2"
O=$(realpath -e -- "$2")
cpu=$3
trial=$4
mode=$5
E=$A/larch3-r18.5ojYkZo9
B=$E/final/install/bin/larch3
D=$A/atg-ab.AcpRA1PF/proofs/Startmat/donors
declare -A trees=([a]="$D/first.pb" [b]="$D/second.pb" [c]="$E/cold/Startmat/solution/witness.pb" [d]="$E/repeat/Startmat/solution/witness.pb")
declare -A hashes=([a]=d10922baf7b61cc1e1d29ade06415e00ee4921705d08f0341912aacbc85df1f2 [b]=170bcd79dadfa5cdcc04587c57f1ebf55a09832ef9933404bd3162bc2e753846 [c]=8bcd3e810ce41ea9a052acda8ff724bc766825797a45f89601d39bd0210ca0a4 [d]=08b2bff673ae497d41ce76948b147daf8d04ebb076521180ee01acb8afedc6c7)
[[ $trial =~ ^([ab]{1,2}|[cd]{1,2}|f[24]|[pq][024h])$ && $cpu =~ ^[0-9]+$ ]]
taskset -pc "$cpu" "$BASHPID" >/dev/null
dest=$O/$mode-$trial
mkdir "$dest"
taskset -pc "$BASHPID" > "$dest/affinity"
digest(){ sha256sum < "$1" | cut -d' ' -f1; }
[[ $(digest "$B") == 113594911cfcdafce71f9d44bb09d56e720c271e1a14e65ee3d30e7acd36173a ]]
left=${trial:0:1}
right=${trial: -1}
prior(){ (cd "$O/$1" && sha256sum --quiet -c SHA256SUMS inputs.sha256); }
pin(){ [[ $(digest "$1") == "$2" ]] || { echo "wrong file: $1" >&2; exit 1; }; }
inputs=("$B")
I=$A/atg-native.BSPHH5Oj
H=$A/atg-ab.AcpRA1PF/proofs/Startmat/lower/source.pb
# Choose one arm of the older portfolio, or none. Fresh replacements
# come from the rebuilt four-call descendants of f2 and f4 exclusively.
portfolio(){
   extra=()
   case $right in
     0) ;;
     h) extra=("$I/donors/both-combined/witness.pb")
        pin "${extra[0]}" 66cbf3b858e369041d7c4e7408d4ac5909f3f7e9b3919ae608272f6f8e715e77;;
     2|4) prior "continue-f$right"
          extra=("$O/continue-f$right/run/witness.pb");;
     *) exit 2;;
   esac
}
case $trial in
 [a-d]*)
   for t in "$left" "$right"; do pin "${trees[$t]}" "${hashes[$t]}"; done
   src=${trees[$left]}
   donors=("${trees[$right]}");;
 f?)
   src=$A/startmat-drift-delivery.sph8fovk/final-drift-s2000-420s-pair1-larch3/final.native.pb
   pin "$src" 24d18bb3f1fff0d30564b6fb8fc5a55c67da0cb6350350fe8cd23bbefae81815
   donors=("$A/bounded-enrichment-round.05lfk1cj/startmat-union-$right/family.pb")
   if [[ $right == 2 ]]; then pin "${donors[0]}" eee92cd2b982606257d6a7b0e03d227aa17fa3b67479cffaaab64561aed51a5a
   else pin "${donors[0]}" 9dfbe9a47e7ba7015943435adcb4382c3d1360fda79318e5372ce4a45dd0423f; fi;;
 [pq]?)
   src=$I/host/record-far/verify/witness.pb
   pin "$src" 14c7e2dbd85cc4f3e357a8b3cc5a4c49e2b8ac90e01b14f496c61721b8bd3e98
   pin "$H" 292f11e70b4255982cf5aa9b415d8526a73ec4cbab0357e79ee7a11686fd73f6
   portfolio
   if [[ $left == p ]]; then
     donors=("$H" "${extra[@]}")
   elif [[ $mode == union ]]; then
     src=$I/host/record-combined/verify/witness.pb
     pin "$src" bb7654bee040459a36701a4507b55c4b204669495980024506f1e03d68b16e7b
     donors=("${extra[@]}" "$H")
   else
     prior "union-$trial"
     # The second historical clade menu included F twice. R18 needs
     # a TREE first, so move the first copy ahead of the rebuilt DAG.
     low=$I/host/record-low/verify/witness.pb
     pin "$low" 8fbc4a375bd24b9181cf4428939c248bf89112a5aa4000553f0f9d3231bd2895
     donors=("$O/union-$trial/source.pb" "$src" "$low")
     if [[ $right == h ]]; then
       donors+=("$I/donors/combined-all/witness.pb" "$I/donors/low-combined-all/witness.pb")
       pin "${donors[3]}" 5c1c1747a1edb89ff078e5ba01c5514234df2c9c8f9f88664a3f978c632d318b
       pin "${donors[4]}" 6318cf847c8392fe473de2af059a499dbc1e5d227ccb490c3228843d70766a6d
     fi
   fi;;
esac
cd "$dest"
case $mode in
 union)
   # Use the historical merger only to materialize the clade menu.
   [[ $left == q ]]
   B=$A/topology-certify.lD1gEaw1/release/larch3
   plan=$I/donors/union-transfer/PLAN.json
   pin "$B" 7fdf260da3d87e74702f7ced561ac21c41fce3090cd184c8f01a0ca312aae93c
   pin "$plan" 073daf975dcb7e8a081be0d63b2d1d3aa78eb66b87c053c51c1f8095594a24b9
   mapfile -t policy < <(perl -MJSON::PP -0777 -ne 'my $a=decode_json($_)->{argv}; print "$a->[$_]\n" for 8..$#$a' "$plan")
   [[ ${policy[0]} == --storage ]]
   sources=("$src" "${donors[@]}")
   ids=
   for i in "${!sources[@]}"; do
     [[ ${sources[i]} != *'"'* && ${sources[i]} != *$'\n'* ]]
     printf 'load(f%d,"%s");\n' "$i" "${sources[i]}" >> merge.l3
     ids+=",f$i"
   done
   printf 'merge(family%s);\nsave(family,"source.pb");\nvalidate(family);\n' "$ids" >> merge.l3
   inputs=("$B" "$plan" "$dest/merge.l3" "${donors[@]}")
   cmd=("$B" --script-mode submission --script "$dest/merge.l3" "${policy[@]}")
   ;;
 exchange)
   [[ ${#trial} == 2 ]]
   args=()
   for donor in "${donors[@]}"; do args+=(--donor "$donor"); done
   args+=(--tbr-passes 0)
   inputs+=("${donors[@]}")
   ;;
 direct|continue)
   if [[ $mode == continue ]];then
     [[ ${#trial} == 2 ]]
     prior "exchange-$trial"
     src=$O/exchange-$trial/run/exchange.pb
   else
     [[ ${#trial} == 1 ]]
   fi
   args=(--founder-arm single --literal-start --founder-work 12000000000 --founder-rounds 1)
   ;;
 *) exit 2;;
esac
sha256sum -- "${inputs[@]}" "$src" > "$dest/inputs.sha256"
if [[ $mode != union ]]; then
  cmd=("$B" optimize --refine --source "$src" --threads 1 --memory-mib 8192 --seconds 1200 --seed 799403361 "${args[@]}" --out "$dest/run")
fi
printf '%q ' taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > "$dest/invoke.cmd"
echo >> "$dest/invoke.cmd"
date -u > "$dest/start"
rc=0
TIMEFORMAT='%3R %3U %3S'
{ time env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > "$dest/stdout" 2> "$dest/stderr" || rc=$?; } 2> "$dest/time"
date -u > "$dest/end"
echo "$rc" > "$dest/code"
cat "$dest/time" "$dest/stdout" "$dest/stderr"
if [[ $mode == union ]]; then
  [[ $rc == 0 && -s source.pb ]]
  if [[ $right == h ]]; then pin source.pb 0dc466c13ea5756950e104c0fa1ffad2b3fb9c851145ba31bf6f2c564edcb6bf; fi
else
  [[ $rc == 0 || $rc == 3 ]]
  cmp "$src" "$dest/run/source.pb"
  if [[ $mode == exchange ]]; then
    for i in "${!donors[@]}"; do cmp "${donors[i]}" "$dest/run/input-$i.pb"; done
  fi
fi
sha256sum --quiet -c "$dest/inputs.sha256"
(cd "$dest" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
