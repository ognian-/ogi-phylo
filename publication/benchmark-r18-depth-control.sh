#!/usr/bin/env bash
# Continue R17 at the larger work cap from the last identical stage.
# Preserve the automatic controller's quiet and flat counters explicitly.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 2 )) || die 'usage: control R17_ARCHIVE NEW_DIRECTORY'
r=$(realpath -e -- "$1")
bin=$r/final/install/bin/larch3
src=$r/cold/d4
parent=$src/solution/step-4
mkdir -- "$2"
cd -- "$2"
[[ $(digest "$bin") == 834cbc109c90abe8e99e21b24805c72dbb537490ddf7b37c6371e4a8fc22290b &&
   $(digest "$parent/discovery.bin") == 654ae25d31c9598ec1e5f64c61c155ef3e20d80c0e099e5b4430b013fff87022 &&
   $(digest "$parent/proof.txt") == 4f936658bf999fb798ff3d4481def7412d5cbaf4b3cba48268fec4022aaf33f6 ]] || die 'baseline provenance'
"$here/benchmark-r17-release-stages.sh" "$src" > prefix.tsv
awk -F'\t' '$1=="d4"&&$4<=4' "$here/R17-cold-stages.tsv" | cmp - <(awk -F'\t' 'NR>1&&$4<=4' prefix.tsv)
read -r before checks previous n d < <(awk -F'\t' '$4==4 && $5=="release" && $31=="true" {print $16,$17,$9,$28,$29}' prefix.tsv)
budget=$(row "$here/R17-d4-recovery.tsv" cold | cut -f10)
[[ $before == 218028758686 && $checks == 18896230881 && $budget == 326025531036 ]] || die 'budget mismatch'
flat=2
quiet=2
sha256sum -- "$bin" "$parent"/{proof.txt,source.pb,RESULT.json,discovery.bin} "$here"/benchmark-r18-depth-control.sh > inputs.sha256
tab stage policy cap check_cap lower work verify_work cumulative cumulative_verify pack_n pack_d restored saved passes quiet proof_sha256 state_sha256 > stages.tsv
for ((i=5;i<16;++i)); do
    cap=$((budget-before))
    allow=$((120000000000-checks))
    reserve=$(fields "$parent/RESULT.json" verify_work)
    if (( cap < 200000000 || allow <= reserve )); then break; fi
    release=()
    mode=depth2
    sweeps=2
    target=44000000000
    if (( flat )); then
        sweeps=4
        mode=depth4
        if (( quiet )); then release=(--release); mode=release; target=96000000000; fi
    fi
    # Deliberately nonbinding fresh wall limits. Model the abundant-time
    # branch for the original controller at the larger work allowance.
    if (( i<15 && cap>=24000000000 )); then
        if (( cap>target )); then cap=$target; fi
        if (( allow>=4000000000 )); then allow=$((allow-allow/4)); fi
    fi
    out=$PWD/step-$i
    cmd=("$bin" certify --resume "$parent" --out "$out" --depth-sweeps "$sweeps"
         "${release[@]}" --branch-percent 0 --work "$cap" --verify-work "$allow" --seconds 1800 --memory-mib 16384)
    printf '%q ' env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > "cmd-$i.sh"
    echo >> "cmd-$i.sh"
    rc=0
    env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > "run-$i.json" 2> "err-$i" || rc=$?
    echo "$rc" > "code-$i"
    [[ $rc == 0 || $rc == 3 ]] || { cat "err-$i" >&2; die "failed stage $i"; }
    cmp "run-$i.json" "$out/RESULT.json"
    cmp "$parent/source.pb" "$out/source.pb"
    read -r verified lower work verify prior proof < <(fields "$out/RESULT.json" 'verified lower_bound work verify_work prior_proof_sha256 proof_sha256')
    [[ $verified == true && $prior == "$(digest "$parent/proof.txt")" && $proof == "$(digest "$out/proof.txt")" &&
       $lower -ge $previous && $work -le $cap && $verify -le $allow ]] || die 'receipt check'
    awk -v name=discovery -f "$here/benchmark-banks.object.awk" "$out/RESULT.json" > "discovery-$i.json"
    read -r a b restored saved passes < <(fields "discovery-$i.json" 'last_pack_n last_pack_d restored checkpointed passes')
    before=$((before+work))
    checks=$((checks+verify))
    if (( lower==previous )); then flat=$((flat+1)); else flat=0; fi
    # 128-bit cross products in the native controller. gawk -M evaluates
    # integer products exactly whenever the operands are integral.
    if (( !flat )) || awk -M -v a="$a" -v b="$b" -v n="$n" -v d="$d" 'BEGIN{exit !(b&&d&&100*(a*d-b*n)>b*d)}'; then
        quiet=0
    else
        quiet=$((quiet+1))
    fi
    n=$a; d=$b; previous=$lower
    state=-
    if [[ $saved == true ]]; then state=$(digest "$out/discovery.bin"); fi
    tab "$i" "$mode" "$cap" "$allow" "$lower" "$work" "$verify" "$before" "$checks" "$n" "$d" "$restored" "$saved" "$passes" "$quiet" "$proof" "$state" |
        tee -a stages.tsv
    if [[ $saved != true && $flat -gt 0 ]]; then break; fi
    parent=$out
    if [[ $saved != true || ( $quiet -ge 3 && $passes == 0 ) || ( $quiet -ge 5 && $mode == release ) ]]; then break; fi
done
sha256sum --quiet -c inputs.sha256
checksums > SHA256SUMS
