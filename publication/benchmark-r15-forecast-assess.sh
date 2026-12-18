#!/usr/bin/env bash
# The separate evaluator is the only program given outcome files.
set -euo pipefail
export LC_ALL=C
(( $# >= 3 )) || { echo 'usage: assess SCORE NEW_DIR PLAN_DIR...' >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
scorer=$(realpath -e -- "$1")
mkdir -- "$2"
out=$(realpath -e -- "$2")
shift 2
header(){ local IFS=$'\t'; printf '%s\n' "$*"; }
sha(){ sha256sum <"$1" | cut -d' ' -f1; }
header case arm added keep incidence covers blocked universal separating_pairs outside_pairs \
    weakest_ticks outside strict_outside full_hits hits outside_hits strict_hits \
    total_mass_n kept_mass_n full_d old_n old_d old_cap_ticks full_n full_cap_ticks \
    drop_n best_n best_d cap_ticks full_gain_low gain_low gain_high >"$out/scores.tsv"
header case arm paid old_n old_d old_cap_ticks fit_n fit_d fit_cap_ticks gain_low gain_high \
    lower work verify_work elapsed_ns proof history >"$out/refits.tsv"
header case frame parent history added incidence covers old_cap_ticks den exchanges updates \
    profiles energy rank plan_seconds >"$out/panels.tsv"
sha256sum -- "$scorer" "$here"/benchmark-r15-forecast{*.cpp,*.hpp,*.sh,*md} "$here"/bench-json.awk >"$out/inputs.sha256"
for dir; do
    plan=$(realpath -e -- "$dir")
    name=$(basename -- "$plan")
    (
        cd -- "$plan"
        sha256sum --quiet -c PLAN.sha256 inputs.sha256
        IFS=$'\t' read -r source_dir f <source.tsv
        h="$source_dir/HISTORY.tsv"
        digest=$(sha "$h")
        [[ $(awk -v keys='verified history_sha256' -f "$here/bench-json.awk" "$source_dir/RESULT.json") == "$(header true "$digest")" ]]
        awk -F '\t' -v f="$f" '$1=="F"&&$2==f{print "E\t" f;exit}{print}' "$h" | cmp - OLD.tsv
        awk -F '\t' -v f="$f" '$1=="R"&&$2==f' "$h" | cmp - BATCH.tsv
        parent=$(awk -F '\t' '$1=="P" {print $3; exit}' OLD.tsv)
        printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$name" "$f" "$parent" "$digest" "$(tail -1 panel.tsv)" "$(cat cost.tsv)" >>"$out/panels.tsv"
        sha256sum -- "$plan"/{source.tsv,PLAN.sha256,inputs.sha256} "$h" "$source_dir/RESULT.json" >>"$out/inputs.sha256"
        "$scorer" "$name" "$h" "$f" >>"$out/scores.tsv"
        for arm in direct displaced joint spectral;do
            fit=$plan-$arm
            [[ -d $fit ]] || continue
            (cd -- "$fit";sha256sum --quiet -c SHA256SUMS)
            sha256sum -- "$fit/SHA256SUMS" >>"$out/inputs.sha256"
            history=$(sha "$fit/run/HISTORY.tsv")
            [[ $(awk -v keys='verified converged limited violations history_sha256' -f "$here/bench-json.awk" "$fit/run/RESULT.json") == "$(header true true false 0 "$history")" ]]
            stats=$(awk -v keys='work verify_work elapsed_ns' -f "$here/bench-json.awk" "$fit/run/RESULT.json")
            result=$("$scorer" fit "$name" "$arm" "$fit")
            printf '%s\t%s\t%s\t%s\n' "$result" "$stats" "$(sha "$fit/run/proof.txt")" "$history" >>"$out/refits.tsv"
        done
    )
done
cd -- "$out"
sha256sum --quiet -c inputs.sha256
for t in *.tsv;do awk -F '\t' 'NR==1{n=NF}NF!=n{exit 1}' "$t"; done
sha256sum -- *.tsv inputs.sha256 >SHA256SUMS
