#!/usr/bin/env bash
# Test accounting, pinning and fresh-process orchestration on an archived report.
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
[[ $# == 2 && $1 == --r7 ]] || { echo 'pass --r7 DIR' >&2; exit 1; }
export FIXTURE=$2/deeper/s2/checked.json
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cat > "$tmp/mock" <<'MOCK'
#!/bin/bash
set -euo pipefail
[[ $PATH == /nonexistent ]]
if [[ $1 == verify ]]; then
    [[ $2 == --certificate && -f $3/proof.txt && -f $3/source.pb &&
       ! -e $3/discovery.bin && ! -e $3/RESULT.json ]]
    /bin/cat "$FIXTURE"
    exit 0
fi
[[ $1 == certify && $2 == --resume && $4 == --out && $6 == --branch-bank && $7 == compact &&
   $8 == --branch-percent && $9 == 100 && ${11} == --branch-scale && ${13} == --work ]]
prior=$3 out=$5 mode=${10} scale=${12} cap=${14}
case "$out" in
    */short-*/s1/run) [[ $scale == 1 && $cap == 80000001 && $prior == */seed ]] ;;
    */short-*/s2/run) [[ $scale == 1 && $cap == 80000000 && $prior == "${out%/s2/run}/s1/run" ]] ;;
    */long-*/s1/run) [[ $scale == 2 && $cap == 160000001 && $prior == */seed ]] ;;
    *) exit 2 ;;
esac
hits=0
case "$out" in
    */*-cache/*) [[ $mode == --leaf-cache ]]; hits=2 ;;
    *) [[ $mode == --revalidate ]] ;;
esac
/bin/mkdir "$out"
/bin/cp "$prior"/{proof.txt,source.pb,discovery.bin} "$out/"
read -r digest _ < <(/usr/bin/sha256sum "$prior/proof.txt")
if [[ ${FAULT:-} == parent ]]; then digest=bad; fi
if [[ ${FAULT:-} == receipt ]]; then echo wrong >> "$out/proof.txt"; fi
if [[ ${FAULT:-} == scale ]]; then scale=3; fi
if [[ ${FAULT:-} == state ]]; then echo changed > "$out/discovery.bin"; fi
prefix=$(/usr/bin/sed 's/"status":"verified"/"status":"bounded"/;s/}$//' "$FIXTURE")
cat_prefix() {
    printf '%s,"starter_policy":"resume","prior_proof_sha256":"%s","certify_work":1,"improvement_work":70146595,' "$prefix" "$digest"
    printf '"discovery":{"status":"limited","restored":true,"checkpointed":true,"branch_percent":100,"branch_scale":%s,' "$scale"
    printf '"branch_timeout":false,"branch_compact":true,"branch_proved":false,"branch_rows":20,"checkpoint_nodes":11,"checkpoint_leaves":5,'
    printf '"checkpoint_bytes":34,"checkpoint_advanced":1,"checkpoint_saturated":false,"checkpoint_truncated":false,'
    printf '"branch_work":90,"branch_ns":40,"branch_pivots":50,"branch_nodes":10,"branch_leaves":5,"branch_repairs":1,"branch_violations":1,'
    printf '"survivors":0,"reused_splits":3,"reused_leaves":2,"revalidated_leaves":2,"discarded_leaves":0,"replayed_leaf_work":10,'
    printf '"leaf_checks":5,"leaf_check_work":12,"distinct_leaves":5,"duplicate_leaves":2,"duplicate_work":8,"repair_leaves":2,'
    printf '"cached_leaves":%s,"cached_work":1,"skipped_work":2}}\n' "$hits"
}
cat_prefix > "$out/RESULT.json"
/bin/cat "$out/RESULT.json"
exit 3
MOCK
chmod +x "$tmp/mock"
cmd=("$here/benchmark-exclusions.sh" --binary "$tmp/mock" --r7 "$2" --work 160000001 --parts 2 --long-scale 2)
"${cmd[@]}" --out "$tmp/out" >/dev/null
sha256sum --quiet -c "$tmp/out"/{pins,outputs}.sha256 "$tmp/out"/*/s*/files.sha256
awk -F '\t' 'NR==1 {for(i=1;i<=NF;i++) col[$i]=i; next}
  {calls=($1~/^short-/ ? 2 : 1)
   if ($2!=calls || $3!=613 || $5!=0 || $6!=-15 || $7!=11 || $9!=calls ||
       $(col["unused_work"])!=160000001-70146596*calls || $(col["cached_leaves"])!=($1~/-cache$/ ? 2*calls : 0) ||
       $(col["distinct_leaves"])!=5*calls || $(col["duplicate_work"])!=8*calls) exit 1}
  END {if(NR!=5)exit 1}' "$tmp/out/results.tsv"
FAULT=state "${cmd[@]}" --out "$tmp/state" --arms short-plain >/dev/null
awk -F '\t' 'NR==2 && $9!=1{exit 1}' "$tmp/state/results.tsv"
for failure in parent receipt scale; do
    if FAULT="$failure" "${cmd[@]}" --arms long-cache --out "$tmp/$failure" >"$tmp/stdout" 2>"$tmp/stderr"; then
        echo "accepted bad $failure" >&2
        exit 1
    fi
    case "$failure" in
        parent) grep -q 'wrong parent or work' "$tmp/stderr" ;;
        receipt) grep -q 'changed or missing .*proof.txt' "$tmp/stderr" ;;
        scale) grep -q 'wrong policy' "$tmp/stderr" ;;
    esac
done
echo 'exclusion harness fixture passed'
