#!/usr/bin/env bash
# Read-only postprocessing. Keep the optimizer, proof production, internal
# checks and independent replay on separate clocks and accounting bases.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
[[ $# == 1 && -s $1/results.tsv && -s $1/gates.tsv ]] || {
    echo 'Usage: publication/benchmark-metrics.sh BENCHMARK_OUTPUT' >&2
    exit 2
}
root=$(realpath -e -- "$1")
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
tab trial kind case initial lower upper upper_UA lower_owner upper_owner witness_total witness_UA optimization \
    guidance guide_sites guide_work profile_work optimizer_profile_work tbr_work proof_work \
    internal_verify_work proof_peak_bytes produce_s produce_cpu_s replay_s replay_cpu_s replay_work replay_peak_bytes \
    elapsed_ns seconds memory_mib prior closed_early pilot_limited optimization_seconds optimization_ns \
    work_limit verify_work_limit source_file_sha256

while IFS=$'\t' read -r tag kind label initial low high ua _ _ _ _ _ replay_work replay_peak source_hash lower_owner upper_owner witness_total witness_ua; do
    [[ $tag != trial ]] || continue
    [[ $tag =~ ^[[:alnum:]-]+$ ]] || exit 1
    dir=$root/$tag
    [[ -s $dir/verify.stdout && -s $dir/timing.tsv ]] || exit 1
    search=- opt= profile=- intake=- tbr=- proof=- internal=- peak=-
    method=- sites=- guide=-
    elapsed_ns=- seconds=- memory=- prior=- early=- limited=- opt_seconds=- opt_ns=- work_cap=- verify_cap=-
    case "$kind" in
        replay) ;;
        warm)
            opt=$dir/run search=refine
            report=$(fields "$dir/certify.stdout" 'work verify_work peak_bytes')
            read -r proof internal peak <<< "$report" ;;
        fresh|checkpoint)
            run=$dir/run
            [[ $(sha256sum < "$run/source.pb" | cut -d' ' -f1) == "$source_hash" ]] || {
                echo "changed input at $tag" >&2; exit 1
            }
            report=$(fields "$run/RUN.json" 'prior optimized refine guidance guide_sites guidance_work profile_work work verify_work')
            read -r prior searched refine method sites guide profile proof internal <<< "$report"
            [[ $prior == false && $kind == fresh || $prior == true && $kind == checkpoint ]] || exit 1
            report=$(fields "$run/RUN.json" 'elapsed_ns seconds memory_mib closed_early pilot_limited optimization_seconds optimization_ns work_limit verify_work_limit')
            read -r elapsed_ns seconds memory early limited opt_seconds opt_ns work_cap verify_cap <<< "$report"
            ((proof<=work_cap && internal<=verify_cap)) || { echo "proof budget exceeded at $tag" >&2; exit 1; }
            search=early
            if [[ $searched == true ]]; then
                opt=$run/optimization search=full
                if [[ $refine == true ]]; then search=refine; fi
            fi
            peak=$(fields "$run/certificate/RESULT.json" peak_bytes)
            if [[ -s $run/evidence/RESULT.json ]]; then
                extra=$(fields "$run/evidence/RESULT.json" peak_bytes)
                if ((extra>peak)); then peak=$extra; fi
            fi ;;
        *) exit 1 ;;
    esac
    if [[ -n $opt ]]; then
        report=$(fields "$opt/RESULT.json" 'profile_work tbr_work')
        read -r intake tbr <<< "$report"
    fi
    times=$(awk -F '\t' '
        $2=="verify" { replay++; sec=$4; cpu=$5+$6; next }
        { wall+=$4; production+=$5+$6 }
        END {if(replay!=1)exit 1; printf "%.3f %.3f %.3f %.3f\n",wall,production,sec,cpu}
    ' "$dir/timing.tsv")
    read -r elapsed cpu verify_elapsed verify_cpu <<< "$times"
    tab "$tag" "$kind" "$label" "$initial" "$low" "$high" "$ua" "$lower_owner" "$upper_owner" "$witness_total" "$witness_ua" \
        "$search" "$method" "$sites" "$guide" "$profile" "$intake" "$tbr" "$proof" "$internal" "$peak" \
        "$elapsed" "$cpu" "$verify_elapsed" "$verify_cpu" "$replay_work" "$replay_peak" \
        "$elapsed_ns" "$seconds" "$memory" "$prior" "$early" "$limited" "$opt_seconds" "$opt_ns" \
        "$work_cap" "$verify_cap" "$source_hash"
done < "$root/results.tsv"
awk -F '\t' '$NF=="INCOMPLETE" {print "incomplete trial " $1, $2 >"/dev/stderr"; fail=1} END{exit fail}' "$root/gates.tsv"
