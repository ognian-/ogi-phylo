#!/usr/bin/env bash
# Private fixture. The archived replay supplies only identity and interval fields.
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
[[ $# == 2 && $1 == --r7 ]] || { echo 'pass --r7 DIR' >&2; exit 1; }
export FIXTURE=$2/deeper/s2/checked.json
tmp=$(mktemp -d)
trap 'find "$tmp" -depth -type f -delete; find "$tmp" -depth -type d -empty -delete' EXIT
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
   ${13} == --work && ${21} == --basis-reuse && ${23} == --prefix && $# == 24 ]]
prior=$3 out=$5 scale=${12} cap=${14} policy=${22}
writer=${24}
[[ $scale == 64 ]]
case "$out" in
    */boxes-"$policy"/s1/run) [[ $cap == 22000000000 && $writer == standard && $prior == */seed ]] ;;
    */prefix-"$writer"/s1/run) [[ $cap == 200000000000 && $policy == siblings && $prior == */seed ]] ;;
    */prefix-"$writer"/s2/run)
        [[ $cap == 22000000000 && $policy == siblings && $prior == "${out%/s2/run}/s1/run" ]]
        [[ $(/bin/cat "$prior/discovery.bin") == "$writer" ]] ;;
    *) exit 2 ;;
esac
/bin/mkdir "$out"
/bin/cp "$prior"/{proof.txt,source.pb} "$out/"
echo "$writer" > "$out/discovery.bin"
read -r digest _ < <(/usr/bin/sha256sum "$prior/proof.txt")
prefix=$(/usr/bin/sed 's/"status":"verified"/"status":"bounded"/;s/}$//' "$FIXTURE")
pivots=6 attempts=0 total=48 current=true
if [[ $policy == paired ]]; then attempts=1; total=51; fi
case ${FAULT:-} in
    policy) writer=invalid ;;
    totals) pivots=7 ;;
    proof) echo wrong >> "$out/proof.txt" ;;
    paired) attempts=0 ;;
    stale) current=false ;;
    parent) if [[ $out == */s2/run ]]; then digest=bad; fi ;;
esac
{
    printf '%s,"starter_policy":"resume","prior_proof_sha256":"%s","certify_work":1,"improvement_work":70146595,' "$prefix" "$digest"
    printf '"discovery":{"status":"limited","restored":true,"checkpointed":true,"branch_percent":100,"branch_scale":%s,' "$scale"
    printf '"branch_timeout":false,"branch_compact":true,"branch_proved":false,"branch_rows":20,"checkpoint_nodes":11,"checkpoint_leaves":5,'
    printf '"checkpoint_bytes":34,"checkpoint_advanced":1,"checkpoint_saturated":false,"checkpoint_truncated":false,'
    printf '"state_work":9,"checkpoint_current":%s,"prefix":"%s","checkpoint_open":2,"checkpoint_repeats":0,' "$current" "$writer"
    printf '"checkpoint_savings":0,"checkpoint_write_work":11,"repeated_leaves":0,"initial_splits":6,"initial_leaves":2,'
    printf '"branch_work":90,"branch_ns":40,"branch_pivots":%s,"branch_nodes":16,"branch_leaves":5,"branch_repairs":1,"branch_violations":1,' "$total"
    printf '"survivors":1,"survivor_work":40,"reused_splits":6,"reused_leaves":2,"revalidated_leaves":2,"discarded_leaves":0,"replayed_leaf_work":10,'
    printf '"leaf_checks":5,"leaf_check_work":12,"distinct_leaves":5,"duplicate_leaves":2,"duplicate_work":8,"repair_leaves":2,'
    printf '"basis_reuse":"%s","sibling_snapshots":2,"sibling_restores":2,"sibling_fallbacks":0,"sibling_work":7,' "$policy"
    if [[ $policy == paired ]]; then
        printf '"paired_attempts":%s,"paired_completed":1,"paired_restored":1,"paired_equal":1,' "$attempts"
        printf '"paired_both_closed":1,"paired_parent_only":0,"paired_previous_only":0,"paired_shadow_work":11,"paired_shadow_pivots":3,'
        printf '"paired_parent_work":6,"paired_previous_work":9,"paired_parent_pivots":1,"paired_previous_pivots":3,'
    else
        printf '"paired_attempts":0,"paired_completed":0,"paired_restored":0,"paired_equal":0,'
        printf '"paired_both_closed":0,"paired_parent_only":0,"paired_previous_only":0,"paired_shadow_work":0,"paired_shadow_pivots":0,'
        printf '"paired_parent_work":0,"paired_previous_work":0,"paired_parent_pivots":0,"paired_previous_pivots":0,'
    fi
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
cmd=("$here/benchmark-persistence.sh" --binary "$tmp/mock" --r7 "$2")
"${cmd[@]}" --out "$tmp/full run" >/dev/null
sha256sum --quiet -c "$tmp/full run"/{pins,outputs}.sha256 "$tmp/full run"/*/s*/files.sha256
awk -F '\t' 'NR==1 {n=NF; for(i=1;i<=NF;i++) col[$i]=i; next}
  {calls=($1~/^prefix-/ ? 2 : 1)
   if(NF!=n || $2!=calls || $(col["branch_nodes"])!=16*calls || $(col["work"])!=70146596*calls ||
      $(col["first_survivor_work"])!=41 || $(col["lower"])!=613 || $6!=-15) exit 1}
  END{if(NR!=7)exit 1}' "$tmp/full run/results.tsv"
awk -F '\t' 'NF!=10{exit 1} END{if(NR!=73)exit 1}' "$tmp/full run/depth.tsv"
awk -F '\t' 'NR>1 && ($17!=3 || $18!=2 || $19!=0.666667 || $20!=0.333333){exit 1} END{if(NR!=2)exit 1}' "$tmp/full run/paired.tsv"
awk -F '\t' 'NR>1 && ($8!=0.727273 || $12!=11 || $14!=0){exit 1} END{if(NR!=4)exit 1}' "$tmp/full run/recovery.tsv"
FAULT=stale "${cmd[@]}" --regimes prefix --prefixes standard --out "$tmp/stale" >/dev/null
awk -F '\t' 'NR==2 && ($8!="-" || $12!="-" || $14!="-"){exit 1} END{if(NR!=2)exit 1}' "$tmp/stale/recovery.tsv"
for failure in policy totals proof bin paired parent; do
    menu=(--regimes boxes --policies paired)
    if [[ $failure == parent ]]; then menu=(--regimes prefix --prefixes compact); fi
    if FAULT="$failure" "${cmd[@]}" "${menu[@]}" --out "$tmp/$failure" >"$tmp/stdout" 2>"$tmp/stderr"; then
        echo "accepted bad $failure" >&2
        exit 1
    fi
    case "$failure" in
        policy) grep -q 'wrong policy' "$tmp/stderr" ;;
        totals) grep -q 'profile totals disagree' "$tmp/stderr" ;;
        proof) grep -q 'changed or missing .*proof.txt' "$tmp/stderr" ;;
        bin) grep -q 'invalid depth' "$tmp/stderr" ;;
        paired) grep -q 'invalid pair counts' "$tmp/stderr" ;;
        parent) grep -q 'wrong parent or work' "$tmp/stderr" ;;
    esac
done
echo 'persistence harness fixture passed'
