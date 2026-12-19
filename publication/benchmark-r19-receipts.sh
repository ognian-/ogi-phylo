#!/usr/bin/env bash
# list R19_ARCHIVE previews nominations only. Four arguments stage and
# verify the register. Two arguments replay it from an extracted bundle.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r19-extra.sh"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

# The prepared Startmat record has a separate, better tree. For a native
# comparison start with the actual R18 cold certificate on its own literal.
baseline_for() {
    read -r _ _ _ _ _ target prior baseline expected_obs expected_ref < <(row "$pin" "$id")
    native_target=$target
    if [[ $id == Startmat ]]; then
        read -r _ _ native_target _ lb18 ub18 _ source18 _ witness18 prior_hash _ \
            < <(row "$here/R18-cold-solutions.tsv" Startmat)
        [[ $native_target == "$ub18" && $lb18 == "$baseline" && $source18 == certificate ]] ||
            die 'R18 Startmat cold pin'
        prior_version=4
    else
        read -r _ ub18 _ _ lb18 _ best18 _ _ owner18 sha18 < <(row "$here/R18.tsv" "$id")
        read -r _ _ prior_version pin_lb pin_ub pin_gap prior_hash _ pin_origin \
            < <(row "$here/R18-replay.tsv" "$id" native)
        [[ $ub18 == "$target" && $lb18 == "$baseline" && $best18 == "$prior" &&
           $baseline == "$pin_lb" && $target == "$pin_ub" && $prior_hash == "$sha18" &&
           $pin_gap == "$((target-baseline))" && $pin_origin == "$owner18" ]] || die "R18 native pin $id"
    fi
}

# Keep R18 on native ties, then prefer cold over warm. Record an assisted
# gain over the R18 native benchmark even when a historical proof is still
# stronger. Prefer the single paid donor over a tied chain using that donor.
select_receipts() {
    local panel path track report status value verified lo hi lower upper gap
    controls "$new" "${1:-list}" > "$tmp/controls"
    tab case native native_lower native_tree assisted assisted_lower assisted_tree
    for id in d{1..10} Startmat; do
        baseline_for
        native=retained nlb=$baseline ntree=$native_target
        assisted=- alb=- atree=-
        {
            for panel in cold repeat; do
                path=$panel/$id/solution/certificate
                report=$new/$panel-report/runs.tsv
                if [[ -f $report ]]; then
                    status=$(row "$report" "$id" | cut -f15)
                    [[ $status == bounded || $status == optimal ]] || continue
                elif [[ ! -f $new/$path/RESULT.json ]]; then
                    continue
                fi
                tab "$path" native
            done
            # The post-qualification exchange is a distinct assisted
            # candidate. Never count either launch's partner as a cold input.
            if [[ $id == Startmat && -s $new/postpair/SHA256SUMS &&
                  -s $new/postpair/issue/run/RESULT.json && -s $new/postpair/verify/stdout ]]; then
                tab postpair/issue/run assisted
            fi
            # Keep both historical graft comparisons in the extra ledger.
            awk -F '\t' -v k="$id" '$1==k && $3 !~ /^graft\// { print ($3 != "d4/transfer/atg-paid/run"), $3, $4 }' \
                "$tmp/controls" | sort -s -k1,1 | cut -d' ' -f2-
        } > "$tmp/candidates"
        while read -r path track; do
            [[ -f $new/$path/RESULT.json && $(realpath -e -- "$new/$path/RESULT.json") == "$new/$path/RESULT.json" ]] ||
                die "unsafe or missing nomination $path"
            value=$(fields "$new/$path/RESULT.json" 'verified lower_available upper_available lower_bound upper_bound gap')
            read -r verified lo hi lower upper gap <<< "$value"
            [[ $verified == true && $lo == true && $hi == true && $lower =~ ^(0|[1-9][0-9]{0,5})$ &&
               $upper =~ ^[1-9][0-9]{0,5}$ && $lower -le $upper && $gap == "$((upper-lower))" ]] ||
                die "incomplete nomination $path"
            if [[ $track == native ]]; then
                if (( lower >= nlb && upper <= ntree && (lower > nlb || upper < ntree) )); then
                    native=$path nlb=$lower ntree=$upper
                fi
            elif [[ $id == Startmat ]]; then
                if (( lower >= baseline && upper < native_target )) && [[ $assisted == - || $upper -lt $atree ]]; then
                    assisted=$path alb=$lower atree=$upper
                fi
            elif (( upper == target && lower > baseline )) && [[ $assisted == - || $lower -gt $alb ]]; then
                assisted=$path alb=$lower atree=$upper
            fi
        done < "$tmp/candidates"
        tab "$id" "$native" "$nlb" "$ntree" "$assisted" "$alb" "$atree"
    done
}

if [[ $# == 2 && $1 == list ]]; then
    new=$(realpath -e -- "$2")
    select_receipts
    exit 0
fi
(( $# == 2 || $# == 4 )) ||
    die 'usage: benchmark-r19-receipts.sh BINARY BUNDLE_ROOT [R18_ARCHIVE R19_ARCHIVE]'
bin=$(realpath -e -- "$1")
out=$(realpath -e -- "$2")/receipts
[[ -x $bin && -f $bin && ! -L $out ]] || die 'bad verifier or bundle'
mode=replay
if (( $# == 4 )); then
    mode=audit
    old=$(realpath -e -- "$3")
    new=$(realpath -e -- "$4")
    select_receipts strict > "$tmp/selection"
    mkdir -- "$out"
    cp -- "$tmp/selection" "$out/selection.tsv"
fi

# Called by verify_track in benchmark-r13-replay.sh. Only the files the
# verifier consumes enter this bundle, never the discovery checkpoints.
stage_proof() {
    local src=$new/$3
    if [[ $3 == retained ]]; then
        src=$old/receipts/$1/$2
        if [[ $1 == Startmat && $2 == native ]]; then src=$old/cold/Startmat/solution/certificate; fi
    fi
    stage_certificate "$src" "$out/$1/$2"
}

verify_candidate() {
    local track=$1 owner=$2 lower=$3 cid name path class panel literal witness=- table
    tree=$4
    case $owner in
        retained) [[ $track == native && $tree == "$native_target" ]] || die "retained tree $id" ;;
        graft/*) die 'graft trials belong in the extra ledger' ;;
        postpair/issue/run)
            [[ $id == Startmat && $track == assisted ]] || die 'postpair provenance' ;;
        cold/"$id"/solution/certificate|repeat/"$id"/solution/certificate)
            [[ $track == native ]] || die "cold provenance $id"
            panel=${owner%%/*} ;;
        *)
            read -r cid name path class < <(control "$owner")
            [[ $id == "$cid" && $class == "$track" ]] || die "control provenance $owner" ;;
    esac
    verify_track "$track" "$owner"
    [[ $lb == "$lower" ]] || die "selected lower $id/$track"
    literal=$(digest "$id/$track/source.pb")
    if [[ -f $id/$track/witness.pb ]]; then witness=$(digest "$id/$track/witness.pb"); fi
    if [[ $owner == retained ]]; then
        [[ $id != Startmat || $literal == "$witness18" ]] || die 'wrong R18 Startmat literal'
    elif [[ $owner == postpair/issue/run ]]; then
        # Pin the selected tree separately from both trial witnesses.
        [[ $literal == "$(row "$pin" Startmat | cut -f3)" &&
           $witness == 163742fb812f201d5e6e24700cd7ea2955e8895423b49aa62a6f8e28ced7771d ]] ||
            die 'postpair input or witness mismatch'
        if [[ $mode == audit ]]; then
            local keys='verified lower_bound upper_bound actual_ua source_sha256 witness_sha256 proof_sha256 observations_sha256 reference_sha256'
            local post=$new/postpair
            (cd "$post" && sha256sum --quiet -c SHA256SUMS parents.sha256 &&
                (cd issue && sha256sum --quiet -c SHA256SUMS inputs.sha256) &&
                (cd verify && sha256sum --quiet -c SHA256SUMS inputs.sha256))
            [[ $(fields "$post/verify/stdout" "$keys") == "$(fields "$id/$track/checked.json" "$keys")" &&
               $(fields "$post/issue/run/RESULT.json" "$keys") == "$(fields "$post/verify/stdout" "$keys")" ]] ||
                die 'postpair replay mismatch'
        fi
    elif [[ -n ${panel:-} ]]; then
        if [[ $mode == audit && -f $new/$panel-report/runs.tsv ]]; then
            [[ $(row "$new/$panel-report/runs.tsv" "$id" | cut -f18,19,57,58) == "$(tab "$lb" "$tree" "$literal" "$sha")" ]] ||
                die "cold run mismatch $owner"
        fi
        table=$here/R19-$panel-solutions.tsv
        if [[ -f $table ]]; then
            [[ $(row "$table" "$id" | cut -f5,6,10,11) == "$(tab "$lb" "$tree" "$literal" "$sha")" ]] ||
                die "cold certificate mismatch $owner"
        fi
    else
        check_literal "$id" "$owner" "$literal" "$witness"
        if [[ $mode == audit ]]; then check_control_report "$owner" "$id/$track/checked.json"; fi
        table=$here/R19-extra.tsv
        if [[ -f $table ]]; then
            [[ $(row "$table" "$id" "$name" | cut -f3-5,7-10) == \
               "$(tab "$lb" "$tree" "$sha" "$owner" "$track" "$literal" "$witness")" ]] ||
                die "warm certificate mismatch $owner"
        fi
    fi
}

cd -- "$out"
if [[ $mode == replay ]]; then
    [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular receipt'
    checksums | cmp - SHA256SUMS || die 'incomplete bundle or checksum mismatch'
fi
awk -F '\t' '
    NR==1 && $0=="case\tnative\tnative_lower\tnative_tree\tassisted\tassisted_lower\tassisted_tree" {next}
    NF!=7 || $1!~/^(d[1-9]|d10|Startmat)$/ || seen[$1]++ || !$2 || !$5 ||
      $3!~/^[0-9]+$/ || $4!~/^[0-9]+$/ ||
      ($5=="-" ? ($6!="-" || $7!="-") : ($6!~/^[0-9]+$/ || $7!~/^[0-9]+$/)) {exit 1}
    END {if(NR!=12) exit 1}' selection.tsv || die 'invalid register selection'
expect selection.tsv register.tsv replay.tsv
tab case track version lower upper gap proof_sha256 replay_work origin > "$tmp/replay.tsv"
tab case tree R18_native prior_best R19_native native_gain best_verified native_shortfall certified_gap \
    native_proof native_sha256 native_tree tree_shortfall > "$tmp/register.tsv"
for id in d{1..10} Startmat; do
    baseline_for
    read -r _ native nlb ntree assisted alb atree < <(row selection.tsv "$id")
    verify_candidate native "$native" "$nlb" "$ntree"
    (( nlb >= baseline && ntree <= native_target )) || die "native regression $id"
    nsha=$sha best=$nlb best_tree=$ntree
    # Keep the older historical/imported/prepared comparison even after a
    # new assisted result wins. Every reported endpoint has a replay.
    case $id in
        d1|d10) track=historical ;;
        d4) track=imported ;;
        Startmat) track=prepared ;;
        *) track=- ;;
    esac
    if [[ $track != - ]]; then
        tree=$target
        read -r _ _ other_version pin_lb pin_ub pin_gap other_hash _ < <(row "$here/R18-replay.tsv" "$id" "$track")
        [[ $prior == "$pin_lb" && $tree == "$pin_ub" && $pin_gap == "$((tree-prior))" ]] ||
            die "R18 $track pin $id"
        verify_track "$track" retained
        if [[ $id == Startmat ]]; then
            [[ $(digest Startmat/prepared/witness.pb) == bf9eef054968992bd9b2b398eff964f016f0098786551d17295255cd19dd343b &&
               $(fields Startmat/prepared/checked.json actual_ua) == 1 ]] || die 'prepared Startmat witness mismatch'
        fi
        if (( lb > best )); then best=$lb; fi
        if (( tree < best_tree )); then best_tree=$tree; fi
    fi
    if [[ $assisted != - ]]; then
        verify_candidate assisted "$assisted" "$alb" "$atree"
        if (( lb > best )); then best=$lb; fi
        if (( tree < best_tree )); then best_tree=$tree; fi
    fi
    (( best >= prior && best_tree <= target && best <= best_tree )) || die "inconsistent records $id"
    tab "$id" "$best_tree" "$baseline" "$prior" "$nlb" "$((nlb-baseline))" "$best" "$((best-nlb))" \
        "$((best_tree-best))" "$native" "$nsha" "$ntree" "$((ntree-best_tree))" >> "$tmp/register.tsv"
    if [[ $mode == audit ]]; then tail -1 "$tmp/register.tsv"; fi
done
if [[ $mode == audit ]]; then
    cp -- "$tmp/register.tsv" "$tmp/replay.tsv" .
    checksums > SHA256SUMS
else
    cmp register.tsv "$tmp/register.tsv"
    cmp replay.tsv "$tmp/replay.tsv"
fi
check_inventory
if [[ -f $here/R19.tsv || -f $here/R19-replay.tsv ]]; then
    cmp register.tsv "$here/R19.tsv"
    cmp replay.tsv "$here/R19-replay.tsv"
fi
