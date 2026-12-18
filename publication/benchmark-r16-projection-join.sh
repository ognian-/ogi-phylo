#!/usr/bin/env bash
# Optional fixed-menu follow-up. Neither parent receives any more growth.
set -euo pipefail
export LC_ALL=C
[[ $# == 4 ]] || { echo "usage: [CPU=0] [JOIN=archive] $0 R16_BINARY R15_ARCHIVE PANEL NEW_DIR" >&2; exit 2; }
binary=$(realpath -e "$1")
checker=$(realpath -e "$2/final/build/larch3")
panel=$(realpath -e "$3")
mkdir "$4"
out=$(realpath -e "$4")
joint=$(realpath -e "${JOIN:-$out}")
cpu=${CPU:-0}
target=$panel/compact-repeat-explore/run
donor=$panel/compact-repeat-explore-fixed/run
cmp "$target/source.pb" "$donor/source.pb"
[[ $(sha256sum "$checker" | cut -d' ' -f1) == 14a4e98171742637db43e7c7d7cef3e0243767f513e2c93cc8a85779a2b5676e ]]
sha256sum "$binary" "$checker" "$target"/{source.pb,proof.txt,discovery.bin} \
    "$donor"/{source.pb,proof.txt,discovery.bin} >"$out/inputs.sha256"
limits=(--verify-work 120000000000 --seconds 1200 --memory-mib 4096)
if [[ -z ${JOIN:-} ]]; then
  cmd=(taskset -c "$cpu" env PATH=/nonexistent "$binary" refit --fast --deduplicate --history \
        --mode transfer --resume "$target" --donor "$donor" --out "$out/run" \
        --work 96000000000 "${limits[@]}")
  printf '%q ' "${cmd[@]}" >"$out/command"
  printf '\n' >>"$out/command"
  rc=0
  "${cmd[@]}" >"$out/result.json" 2>"$out/log" || rc=$?
  echo "$rc" >"$out/status"
fi
if [[ -n ${JOIN:-} ]]; then
  cmp <(cut -d' ' -f1 "$joint/inputs.sha256") <(cut -d' ' -f1 "$out/inputs.sha256")
else
  [[ $rc == 0 ]] || { cat "$joint/log" >&2; exit 1; }
fi
cmp "$joint/result.json" "$joint/run/RESULT.json"
cmp "$joint/run/source.pb" "$target/source.pb"
taskset -c "$cpu" env PATH=/nonexistent "$checker" verify --source "$joint/run/source.pb" \
    --proof "$joint/run/proof.txt" "${limits[@]}" >"$out/replay.json"
fields='verified lower_bound upper_bound proof_version'
here=$(cd "$(dirname "$0")" && pwd)
extract() { awk -v keys="$fields" -f "$here/bench-json.awk" "$1"; }
verified=$(extract "$out/replay.json")
reported=$(extract "$joint/result.json")
[[ $verified == "$reported" ]]
history=$(sha256sum "$joint/run/HISTORY.tsv" | cut -d' ' -f1)
grep -Fq "\"history_sha256\":\"$history\"" "$joint/result.json"
sha=$(sha256sum "$joint/run/proof.txt" | cut -d' ' -f1)
grep -Fq "\"proof_sha256\":\"$sha\"" "$out/replay.json"
fields='target_rows donor_rows final_rows paid numerator denominator work verify_work'
values=$(extract "$joint/result.json")
target_sha=$(sha256sum "$target/proof.txt" | cut -d' ' -f1)
donor_sha=$(sha256sum "$donor/proof.txt" | cut -d' ' -f1)
awk -v values="$values" -v target="$target_sha" -v donor="$donor_sha" -v receipt="$sha" '
  BEGIN { OFS="\t"; split(values,x) }
  $1=="P" { parent[$2]=$3 }
  $1=="R" && $3==0 { rows++; if($2==-1) orig[$4]=1 }
  $1=="X" { links++; if($3!="-") recipient[$3]=1 }
  $1=="M" && $2==0 {
      count++
      if($4 in orig) { if($4 in recipient) shared++; else resident++ }
      else if($4 in recipient) imported++
      else other++
  }
  $1=="F" { fits++; n=$8; d=$9 }
  END{
      if(parent[0]!=target || parent[1]!=donor || length(orig)!=x[1] ||
         links!=x[2] || rows!=x[3] || count!=x[4] || n!=x[5] || d!=x[6] ||
         fits!=1 || x[7]>96000000000 || x[8]>120000000000) exit 1
      print "resident_rows","donor_rows","final_rows","payments","numerator","denominator","work","verify_work","paid_resident","paid_shared","paid_imported","paid_other","proof_sha256"
      print values,resident+0,shared+0,imported+0,other+0,receipt
  }' "$joint/run/HISTORY.tsv" >"$out/join.tsv"
cat "$out/join.tsv"
