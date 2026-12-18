#!/usr/bin/env bash
# Private fixture. The archived replay supplies only identity and interval fields.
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
       ! -e $3/discovery.bin && ! -e $3/RESULT.json && $# == 9 ]]
    /bin/cat "$FIXTURE"
    exit 0
fi
[[ $1 == certify && $2 == --resume && $4 == --out && $6 == --branch-bank && $7 == compact &&
   $8 == --branch-percent && $9 == 100 && ${10} == --revalidate && ${11} == --branch-scale &&
   ${13} == --work && ${21} == --basis-reuse && $# == 22 ]]
prior=$3 out=$5 scale=${12} cap=${14} policy=${22}
[[ $prior == */seed && $out == *-"$policy"/long-plain/s1/run ]]
case "$out" in
    */pivots-*/long-plain/s1/run) [[ $scale == 5 && $cap == 200000000000 ]] ;;
    */work-*/long-plain/s1/run) [[ $scale == 64 && $cap == 22000000000 ]] ;;
    *) exit 2 ;;
esac
/bin/mkdir "$out"
/bin/cp "$prior"/{proof.txt,source.pb,discovery.bin} "$out/"
read -r digest _ < <(/usr/bin/sha256sum "$prior/proof.txt")
prefix=$(/usr/bin/sed 's/"status":"verified"/"status":"bounded"/;s/}$//' "$FIXTURE")
pivots=6
case ${FAULT:-} in
    policy) policy=invalid ;;
    totals) pivots=7 ;;
    proof) echo wrong >> "$out/proof.txt" ;;
esac
{
    printf '%s,"starter_policy":"resume","prior_proof_sha256":"%s","certify_work":1,"improvement_work":70146595,' "$prefix" "$digest"
    printf '"discovery":{"status":"limited","restored":true,"checkpointed":true,"branch_percent":100,"branch_scale":%s,' "$scale"
    printf '"branch_timeout":false,"branch_compact":true,"branch_proved":false,"branch_rows":20,"checkpoint_nodes":11,"checkpoint_leaves":5,'
    printf '"checkpoint_bytes":34,"checkpoint_advanced":1,"checkpoint_saturated":false,"checkpoint_truncated":false,'
    printf '"branch_work":90,"branch_ns":40,"branch_pivots":48,"branch_nodes":16,"branch_leaves":5,"branch_repairs":1,"branch_violations":1,'
    printf '"survivors":0,"reused_splits":6,"reused_leaves":2,"revalidated_leaves":2,"discarded_leaves":0,"replayed_leaf_work":10,'
    printf '"leaf_checks":5,"leaf_check_work":12,"distinct_leaves":5,"duplicate_leaves":2,"duplicate_work":8,"repair_leaves":2,'
    printf '"cached_leaves":0,"cached_work":0,"skipped_work":0,"basis_reuse":"%s",' "$policy"
    printf '"sibling_snapshots":2,"sibling_restores":2,"sibling_fallbacks":0,"sibling_work":7,'
    printf '"growth_restores":1,"growth_fallbacks":0,"growth_work":8,"depth_profile":['
    for d in 0 1 2 3 4 8 16 32; do
        if [[ $d != 0 ]]; then printf ','; fi
        if [[ ${FAULT:-} == bin && $d == 8 ]]; then d=7; fi
        printf '{"depth":%d,"solves":2,"pivots":%d,"restored":1,"cold":1,"changes":1,"replayed":1,"truncated":0}' "$d" "$pivots"
    done
    printf ']}}\n'
} > "$out/RESULT.json"
/bin/cat "$out/RESULT.json"
exit 3
MOCK
chmod +x "$tmp/mock"
cmd=("$here/benchmark-pivots.sh" --binary "$tmp/mock" --r7 "$2")
"${cmd[@]}" --out "$tmp/full run" >/dev/null
sha256sum --quiet -c "$tmp/full run"/{pins,outputs}.sha256 "$tmp/full run"/*/profile.sha256
awk -F '\t' 'NR==1 {n=NF; for(i=1;i<=NF;i++) col[$i]=i; next}
  {if(NF!=n || $(col["pivots"])!=48 || $(col["solves"])!=16 || $(col["restored"])!=8 ||
      $(col["replayed"])!=8 || $(col["lower"])!=613 || $(col["growth_work"])!=8 || $5!=-15) exit 1}
  END{if(NR!=7)exit 1}' "$tmp/full run/results.tsv"
awk -F '\t' 'NF!=10{exit 1} END{if(NR!=49)exit 1}' "$tmp/full run/depth.tsv"
awk -F '\t' 'NR>1 && ($4!=1 || $5!=1 || $6!=0 || $16!=3 || $19!=5.625){exit 1} END{if(NR!=7)exit 1}' "$tmp/full run/comparison.tsv"
for failure in policy totals proof bin; do
    if FAULT="$failure" "${cmd[@]}" --regimes work --policies both --out "$tmp/$failure" >"$tmp/stdout" 2>"$tmp/stderr"; then
        echo "accepted bad $failure" >&2
        exit 1
    fi
    case "$failure" in
        policy) grep -q 'unexpected policy' "$tmp/stderr" ;;
        totals) grep -q 'profile totals disagree' "$tmp/stderr" ;;
        proof) grep -q 'changed or missing .*proof.txt' "$tmp/stderr" ;;
        bin) grep -q 'invalid depth' "$tmp/stderr" ;;
    esac
done
echo 'pivot harness fixture passed'
