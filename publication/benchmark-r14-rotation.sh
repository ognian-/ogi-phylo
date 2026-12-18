#!/usr/bin/env bash
# A matched R13 solo parent. Every admitted exchange pays for opening,
# two feedback rounds, transfer back and both verification passes.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-rotation: $*" >&2; exit 1; }
(( $# >= 4 && $# <= 5 )) || die 'usage: benchmark-r14-rotation.sh BINARY R13_ARCHIVE DIR forced|safe|forced-back|safe-back|audit [EXISTING_R14]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
r=$(realpath -e -- "$2")
src=$r/d4/long
verify=$r/final/install/bin/larch3
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
digest() { sha256sum < "$1" | cut -d' ' -f1; }
[[ $(digest "$src/proof.txt") == $(awk '$1=="d4" {print $11}' "$here/R13.tsv") ]] || die 'wrong parent'
[[ -x $bin && -x $verify ]] || die 'missing binary'
arm=$4
budget=400000000000
checks=100000000000
if [[ $arm != audit ]]; then
    (( $# == 4 )) || die 'extra argument'
    dir=$(realpath -e -- "$3")
    opts=(--rotate 1 --rounds 2)
    case "$arm" in
        forced) ;;
        safe) opts+=(--selective);;
        forced-back|safe-back)
            parent=$dir/${arm%-back}
            info=$parent/RESULT.json
            [[ $(fields "$info" verified) == true ]] || die 'unverified donor'
            if [[ $(fields "$info" rotated) == 0 ]]; then
                [[ $arm == safe-back && $(fields "$info" no_change) == true ]] || die 'unexpected no change'
                echo 'Parent retained. No transfer needed.'
                exit 0
            fi
            budget=$(( budget-$(fields "$info" work) ))
            checks=$(( checks-$(fields "$info" verify_work) ))
            opts=(--mode transfer --donor "$parent");;
        *) die 'unknown arm';;
    esac
    (( budget > 0 && checks > 0 )) || die 'no acquisition budget left'
    [[ ! -e $dir/$arm && ! -e $dir/$arm.cmd ]] || die 'choose fresh arm'
    cmd=( "$bin" refit --fast --history --deduplicate --resume "$src" "${opts[@]}"
          --work "$budget" --verify-work "$checks" --seconds 3600 --memory-mib 4096 --out "$dir/$arm" )
    printf '%q ' PATH=/nonexistent "${cmd[@]}" > "$dir/$arm.cmd"
    echo >> "$dir/$arm.cmd"
    PATH=/nonexistent "${cmd[@]}" > "$dir/$arm.json" 2> "$dir/$arm.err"
    cmp "$dir/$arm.json" "$dir/$arm/RESULT.json"
    exit
fi
(( $# == 5 )) || die 'audit requires the run archive'
runs=$(realpath -e -- "$5")
mkdir -- "$3"
out=$(realpath -e -- "$3")
sha256sum -- "$verify" "$here/benchmark-r14-rotation.sh" "$src"/{source.pb,proof.txt,discovery.bin} > "$out/inputs.sha256"
keys='lower_bound upper_bound prior donor_prior numerator denominator added new_paid paid work verify_work peak_bytes history_frames history_work converged'
rot='rotated changed disputed screened scored intrinsic_before intrinsic_after acquisition_work opening_work opening_check'
loss='evaluated rejected_floor rejected_loss left right split_ppm lost_n lost_d lost_rows lost_cuts unmapped_paid unmapped_paid_cuts'
tabs() { local IFS=$'\t'; echo "$*"; }
dashes() { local k missing=(); for k in $1; do missing+=(-); done; tabs "${missing[@]}"; }
parent_pin=$(digest "$src/proof.txt")
header="arm $keys path_work path_verify_work $rot $loss proof_sha256"
echo "${header// /$'\t'}" > "$out/results.tsv"
lineage() {
    # H records the mode and arity. P rows bind the opening(s) to the
    # actual checked input proofs, including the direction of transfer.
    awk -F '\t' -v first="$2" -v second="${3-}" -v fits="$4" '
        $1=="H" { if (++h!=1 || $3!=(second ? "transfer" : "full") || $9!=1+(second!="")) exit 1 }
        $1=="P" {
            if ($2!=p+0 || length($3)!=64 || (p==0 && first!="*" && $3!=first) ||
                (p==1 && $3!=second)) exit 1
            ++p
        }
        $1=="F" { if ($2!=f+0) exit 1; ++f }
        END {if(h!=1 || p!=1+(second!="") || f!=fits) exit 1}
    ' "$1" || die "unexpected lineage $1"
}
check() {
    local name=$1 dir=$2 spent=$3 replay=$4 report=$2/RESULT.json dst=$out/$1 frame info a b code
    local rotations costs
    rotations=$(dashes "$rot")
    costs=$(dashes "$loss")
    mkdir -- "$dst"
    cp -- "$dir"/{proof.txt,source.pb} "$dst/"
    for file in witness.pb plan.txt; do
        if [[ -f $dir/$file ]]; then cp -- "$dir/$file" "$dst/"; fi
    done
    sha256sum -- "$report" "$dir"/{proof.txt,source.pb,HISTORY.tsv} >> "$out/inputs.sha256"
    [[ $(fields "$report" history_sha256) == "$(digest "$dir/HISTORY.tsv")" ]] || die "$name history"
    PATH=/nonexistent "$verify" verify --certificate "$dst" --verify-work "$checks" --seconds 1200 --memory-mib 4096 > "$dst/check.json"
    code='verified lower_bound upper_bound'
    [[ $(fields "$dst/check.json" "$code") == "$(fields "$report" "$code")" &&
       $(fields "$report" verified) == true &&
       $(fields "$dst/check.json" 'observations_sha256 reference_sha256') == "$(awk '$1=="d4" {print $7"\t"$8}' "$here/../docs/atg/horizons_intervals.tsv")" ]] || die "$name receipt"
    case $name in
      solo)
        [[ $(fields "$report" 'mode rounds') == "$(tabs full 2)" ]] || die 'solo treatment'
        lineage "$dir/HISTORY.tsv" "$parent_pin" "" 3;;
      *-back)
        [[ $(fields "$report" 'mode rounds') == "$(tabs transfer 0)" ]] || die 'back treatment'
        lineage "$dir/HISTORY.tsv" "$parent_pin" "$(digest "${dir%-back}/proof.txt")" 1;;
      safe|forced)
        [[ $(fields "$report" 'mode rotations rounds') == "$(tabs rotate 1 2)" ]] || die 'exchange treatment'
        if [[ $name == safe ]]; then
            [[ $(fields "$report" selective) == true ]] || die 'missing selector'
        elif grep -q '"selective"' "$report"; then die 'unexpected selector'; fi
        rotations=$(fields "$report" "$rot")
        if [[ $name == safe ]]; then costs=$(fields "$report" "$loss"); fi
        if [[ $(fields "$report" rotated) == 1 ]]; then
            [[ $(fields "$report" parent_history_sha256) == "$(digest "$dir/PARENT.tsv")" &&
               $(fields "$report" donor_prior) == 11044 ]] || die 'rotation lineage'
            lineage "$dir/PARENT.tsv" "$parent_pin" "" 1
            lineage "$dir/HISTORY.tsv" '*' "$parent_pin" 3
            sha256sum -- "$dir/PARENT.tsv" >> "$out/inputs.sha256"
        else
            [[ $name == safe && $(fields "$report" no_change) == true &&
               $(fields "$report" opening_work) == 0 && ! -e $dir/PARENT.tsv ]] || die 'unexpected fallback'
            lineage "$dir/HISTORY.tsv" "$parent_pin" "" 3
            for file in proof.txt discovery.bin; do
                cmp "$dir/$file" "$runs/growth/d4-base/$file" || die "no-change diverged from solo $file"
            done
        fi;;
    esac
    a=$((spent+$(fields "$report" work)))
    b=$((replay+$(fields "$report" verify_work)))
    (( a <= budget && b <= checks )) || die "$name cap"
    info=$(fields "$report" "$keys")
    tabs "$name" "$info" "$a" "$b" "$rotations" "$costs" "$(digest "$dir/proof.txt")" | tee -a "$out/results.tsv"
}
check solo "$runs/growth/d4-base" 0 0
for policy in forced safe; do
    dir=$runs/rotation/$policy
    check "$policy" "$dir" 0 0
    if [[ $(fields "$dir/RESULT.json" rotated) == 1 ]]; then
        check "$policy-back" "$dir-back" "$(fields "$dir/RESULT.json" work)" "$(fields "$dir/RESULT.json" verify_work)"
    fi
done
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
