#!/usr/bin/env bash
# R10 comparison. Reuse the R9 parent import, independent verifier, native
# job runner, charge and lineage checks. Only the two baselines may be old.
set -euo pipefail

adaptive_usage() {
    cat <<'HELP'
publication/benchmark-adaptive-restarts.sh --binary FILE --r7 DIR --out NEW_DIR [options]

  --r9 DIR                 Recheck pinned R9 control and race instead of producing them.
  --cases d1,d3,d4         Ordered subset.
  --arms adaptive,rows,control,race   All arms have the entire production budget.
  --work 128000000000 --verify-work 120000000000 --seconds 4800 --memory-mib 4096
  --replay-work 120000000000 --replay-seconds 600    Per independent verifier.
  --cpus 0,2,4 --jobs 3    Jobs default to CPU count or one.

The R9 baselines require the original production limits. Omit --r9 for fresh
controls. The unrestricted rows arm has no pilot-round limit.
HELP
}

# Resolve only relative archive members from a pinned, reviewed digest index.
r9_copy() {
    local expected
    expected=$(awk -v path="./$1" '$2==path{print $1; ++n} END{exit n!=1}' "$out/r9.sha256")
    cp -- "$archive/$1" "$2"
    pin "$2" "$expected"
}

adaptive_init() {
    local ledger=$here/CHALLENGERS.tsv set_name digest trial_path arm id file slot cpu
    pin "$ledger" ea2b2e0843db5d48ad246f0e0a11fe9c89608a066f41a029c19993850ae63d2e
    sha256sum -- "$ledger" "$here/benchmark-adaptive-restarts.sh" >> "$out/pins.sha256"
    tab case arm origin binary_sha256 > "$out/origins.tsv"
    if [[ -n $archive ]]; then
        cp -- "$archive/SHA256SUMS" "$out/r9.sha256"
        pin "$out/r9.sha256" 4e24a2a776e098ad356c467659c6d3020c8b64554da88563620319a43d503798
        r9_copy verified.tsv "$out/r9-verified.tsv"
        sha256sum -- "$out"/{r9.sha256,r9-verified.tsv} >> "$out/pins.sha256"
    fi
    while read -r slot cpu id arm; do
        [[ $slot != worker ]] || continue
        trial_path=fresh digest=$(awk 'NR==2{print $1}' "$out/limits.tsv")
        if [[ -n $archive && ( $arm == control || $arm == race ) ]]; then
            if [[ $arm == race ]]; then set_name=pinned-race
            elif [[ $id == d3 ]]; then set_name=confirm-d3
            else set_name=restarts; fi
            trial_path=$set_name/$id/$arm
            if [[ ! -e $out/$set_name-limits.tsv ]]; then
                for file in limits plan; do r9_copy "$set_name/$file.tsv" "$out/$set_name-$file.tsv"; done
                sha256sum -- "$out/$set_name"-{plan,limits}.tsv >> "$out/pins.sha256"
            fi
            digest=$(awk -v w="$work" -v v="$internal" -v s="$seconds" -v m="$memory" '
                NR==2 && $6==w && $7==v && $8==s && $9==m {print $1; ok=1} END{exit !ok}
            ' "$out/$set_name-limits.tsv") || die "$id/$arm R9 production caps differ"
            [[ $(awk -v c="$id" '$1==c' "$out/$set_name-plan.tsv") == $(awk -v c="$id" '$1==c' "$out/plan.tsv") ]] ||
                die "$id/$arm R9 parent or prefix mismatch"
        fi
        tab "$id" "$arm" "$trial_path" "$digest" >> "$out/origins.tsv"
    done < "$out/order.tsv"
    sha256sum -- "$out/origins.tsv" >> "$out/pins.sha256"
    tab case stage attempted verified work_cap verify_cap work verify_work lower_bound proof_sha256 \
        prior_proof_sha256 status restored passes first_round_work first_round_lower second_round_work \
        second_round_lower projected_next_work restore_fit_work first_pack_n first_pack_d second_pack_n \
        second_pack_d charge_rising projected_gain checkpointed start_pass extra_parent extra_reason recipient published > "$out/adaptive.tsv"
}

archived_arm() {
    local file path
    path=$(awk -v c="$id" -v a="$arm" '$1==c && $2==a {print $3; n++} END{exit n!=1}' "$out/origins.tsv")
    mkdir run
    for file in run/{proof.txt,source.pb,RESULT.json,discovery.bin} certify.{cmd,json,timing}; do
        r9_copy "$path/$file" "$file"
    done
    awk -v p="$path" -v proof="$(hash run/proof.txt)" -v source="$source_sha" -v o="$obs" -v r="$ref" \
        -v l="$(fields certify.json lower_bound)" -v h="$upper" '
        $1==p && $2==l && $3==h && $4==0 && $5==proof && $6==o && $7==r && $8==source && $9=="true" {n++}
        END{exit n!=1}
    ' "$out/r9-verified.tsv" || die "$path missing R9 replay"
    r9_copy "$path/timing.tsv" original-timing.tsv
    awk -F '\t' -v c="$id" -v a="$arm" 'BEGIN{OFS=FS}
        $1==c && $2==a && $3=="certify" && ($4==0 || $4==3) {
            $3="archived_certify"; print; n++
        } END{exit n!=1}' original-timing.tsv > timing.tsv
}

# The shared audit already checks each verified child's parent and endpoint,
# the recipient, continuation, published proof and the two cumulative meters.
adaptive_stage() {
    local features duration leader=full other=proof
    features=$(tab - - - - - - - - -)
    duration=$(fields "$stage.json" seconds)
    if [[ $entered == true ]]; then
        ((duration>0 && duration<=deadline)) || die "$id/$stage invalid duration"
        if [[ $stage == resume ]]; then
            ((limit==cap-pilot_work && vlimit==vcap-pilot_verify)) || die "$id invalid continuation remainder"
        else
            ((duration<=deadline/divisor)) || die "$id/$stage excessive pilot time"
        fi
    fi
    if [[ $stage == extra ]]; then
        if ((${bounds[proof]:--1} > ${bounds[full]:--1})); then leader=proof other=full; fi
        if [[ $entered == true ]]; then
            [[ $extra_reason == competitive && $extra_parent == "$other" && -n ${bounds[$leader]:-} ]] ||
                die "$id extra pilot did not extend the trailing route"
        else
            [[ $extra_parent == none && $extra_reason != competitive ]] || die "$id inconsistent skipped extra pilot"
        fi
        if [[ $checked == true ]] && [[ $lower -gt ${bounds[$leader]} || ( $lower -eq ${bounds[$leader]} && $other == full ) ]]; then
            leader=extra
        fi
        [[ $recipient == "$leader" ]] || die "$id adaptive winner mismatch"
    fi
    if [[ $checked == true ]]; then
        features=$(fields "$stage.json" 'restore_fit_work first_pack_n first_pack_d second_pack_n second_pack_d charge_rising projected_gain checkpointed start_pass')
    fi
    tab "$(tail -n1 race.tsv)" "$features" "$extra_parent" "$extra_reason" "$recipient" "$published" >> adaptive.tsv
}

adaptive_summary() {
    awk -F '\t' -v arms="$arms" -v labels="$cases" -v output="$out/comparison.tsv" '
        BEGIN{OFS=FS; n=split(arms,a,","); m=split(labels,c,",")}
        FNR==1 {if(FILENAME==ARGV[3]) print $0,"r9_lb","vs_r9","origin","producer_sha256"; next}
        FILENAME==ARGV[1] {tree[$1]=$2; hist[$1]=$3; prior[$1]=$4; r9[$1]=$6; next}
        FILENAME==ARGV[2] {origin[$1,$2]=$3; digest[$1,$2]=$4; next}
        {
            if(NF!=39 || seen[$1,$2]++ || !origin[$1,$2] || $6!=tree[$1] || $9!=prior[$1] || $10!=hist[$1])exit 1
            score[$1,$2]=$5; start[$1]=$4
            if($2=="adaptive")winner[$1]=$23
            if(origin[$1,$2]=="fresh") fresh[$1]+=$14
            else archived[$1]+=$14
            print $0,r9[$1],$5-r9[$1],origin[$1,$2],digest[$1,$2]
        }
        function val(id,p){return seen[id,p]?score[id,p]:"-"}
        function diff(id,p){return seen[id,"adaptive"]&&seen[id,p]?score[id,"adaptive"]-score[id,p]:"-"}
        END {
            print "case","parent_lower","adaptive","rows","control","race","recipient","adaptive_vs_control",
                "adaptive_vs_race","adaptive_vs_rows","r9_lb","historical_lb","fresh_work","archived_work" > output
            for(i=1;i<=m;++i){
                id=c[i]; for(j=1;j<=n;++j)if(!seen[id,a[j]])exit 1
                print id,start[id],val(id,"adaptive"),val(id,"rows"),val(id,"control"),val(id,"race"),
                    (winner[id]?winner[id]:"-"),diff(id,"control"),diff(id,"race"),diff(id,"rows"),
                    r9[id],hist[id],fresh[id]+0,archived[id]+0 > output
            }
        }
    ' "$here/CHALLENGERS.tsv" "$out/origins.tsv" "$out/results.tsv" > "$out/extended.tsv"
    mv -- "$out/extended.tsv" "$out/results.tsv"
    sha256sum -- "$out"/{comparison,results,adaptive,race,timing}.tsv "$out"/{pins,trials}.sha256 > "$out/outputs.sha256"
    cat "$out/comparison.tsv"
}

source "$(dirname -- "${BASH_SOURCE[0]}")/benchmark-restarts.sh" "$@"
