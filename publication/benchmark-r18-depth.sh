#!/usr/bin/env bash
# Enter one successful R17 stage before the first saved integer stall.
# This lets solve observe the actual transition instead of a forced policy.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 5 )) || die 'usage: run BIN R17_ARCHIVE d1|d3|d4 original|crossing NEW_DIRECTORY'
bin=$(realpath -e -- "$1")
r=$(realpath -e -- "$2")
id=$3
arm=$4
src=$r/cold/$id
verify=$r/final/install/bin/larch3
case "$id-$arm" in
    d1-original) step=1; state=e8d0a23570305986e3af7b8e75b6f6b3c195bac2e1608a1e8069ce2f07576c3c;;
    d3-original) step=4; state=1dc8d2566547e8f2ceb991d5ab629e8a9215586c3296b421daae5723166374eb;;
    d4-original|d4-crossing) step=2; state=d6770ea43a6b7efcb39cc38988e044756305a7d96436b685c9a942c639995016;;
    *) die 'unknown case or budget';;
esac
prior=$src/solution/step-$step
mkdir -- "$5"
cd -- "$5"
read -r _ trial old seconds _ memory budget verification _ < "$src/request.tsv"
[[ $old == 834cbc109c90abe8e99e21b24805c72dbb537490ddf7b37c6371e4a8fc22290b &&
   $old == "$(digest "$verify")" && $(digest "$prior/discovery.bin") == "$state" ]] || die 'wrong parent or verifier'
"$here/benchmark-r17-release-stages.sh" "$src" > prefix.tsv
awk -F'\t' -v id="$id" '$1==id' "$here/R17-cold-stages.tsv" | cmp - <(tail -n +2 prefix.tsv)
read -r cost meter initial < <(awk -F'\t' -v s="$step" '$4==s&&$6=="true"&&$11>0 {print $16,$17,$9}' prefix.tsv)
read -r plateau y < <(awk -F'\t' '$4>0&&$6=="true"&&$11==0 {print $4,$9;exit}' prefix.tsv)
[[ $((step+1)) == "$plateau" && $initial == "$y" ]] || die 'missed first stall'
if [[ $arm == crossing ]]; then budget=$(row "$here/R17-d4-recovery.tsv" cold | cut -f10); fi
work=$((budget-cost))
checks=$((verification-meter))
read -r _ _ founder _ _ tree _ _ obs ref < <(row "$here/benchmark-r17-release.tsv" "$id")
proof=$(digest "$prior/proof.txt")
[[ $(fields "$prior/RESULT.json" 'verified lower_bound upper_bound proof_sha256 observations_sha256 reference_sha256') == \
   "$(tab true "$initial" "$tree" "$proof" "$obs" "$ref")" &&
   $(digest "$src/solution/source.pb") == "$founder" ]] || die 'wrong source or parent'
sha256sum -- "$bin" "$verify" "$prior"/{RESULT.json,source.pb,proof.txt,discovery.bin} "$src/solution"/{RUN.json,source.pb} \
    "$src/request.tsv" "$here"/benchmark-r18-depth{.sh,-plan.md} "$here"/R17-{cold-stages,d4-recovery}.tsv > inputs.sha256
tab case arm trial step prefix prefix_verify budget checks work verify_work seconds memory > limits.tsv
tab "$id" "$arm" "$trial" "$step" "$cost" "$meter" "$budget" "$verification" "$work" "$checks" "$seconds" "$memory" >> limits.tsv
cmd=("$bin" solve --profile frontier --source "$src/solution/source.pb" --resume "$prior"
     --out "$PWD/run" --work "$work" --verify-work "$checks" --seconds "$seconds" --memory-mib "$memory")
printf '%q ' env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > command.sh
echo >> command.sh
rc=0
env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > stdout.json 2> stderr || rc=$?
echo "$rc" > code
[[ $rc == 0 || $rc == 3 ]] || { cat stderr >&2; die "solve returned $rc"; }
cmp run/RESULT.json stdout.json
cmp "$prior/source.pb" run/witness.pb
cmp "$prior/proof.txt" run/evidence/proof.txt
cmp "$prior/discovery.bin" run/evidence/discovery.bin
env -i PATH=/nonexistent LC_ALL=C "$verify" verify --solution "$PWD/run" \
    --seconds 1200 --verify-work 120000000000 --memory-mib "$memory" > checked.json
cmp stdout.json checked.json
[[ $(fields checked.json 'verified upper_bound observations_sha256 reference_sha256 evidence_proof_sha256') == \
   "$(tab true "$tree" "$obs" "$ref" "$proof")" ]] || die 'wrong result identity'
[[ $(fields run/RUN.json 'profile resume optimized work_limit verify_work_limit') == \
   "$(tab frontier true false "$work" "$checks")" ]] || die 'wrong campaign'
read -r w v < <(fields run/RUN.json 'work verify_work')
(( w<=work && v<=checks )) || die 'cap exceeded'
sha256sum --quiet -c inputs.sha256
checksums > SHA256SUMS
cat checked.json run/RUN.json
