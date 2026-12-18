#!/usr/bin/env bash
# Replay all fifteen receipts without checkpoints or price files. Record
# the requested search separately from the format of the proof it produced.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-panel-check: $*" >&2; exit 1; }
(( $# == 3 )) || die 'usage: benchmark-r13-panel-check.sh VERIFIER PANEL NEW_DIR'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
panel=$(realpath -e -- "$2")
mkdir -- "$3"
out=$(realpath -e -- "$3")
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
keys='lower_bound upper_bound prior donor_prior rows columns paid other_paid work verify_work peak_bytes elapsed_ns history_frames history_bytes history_work history_sha256 fast converged violations'
printf 'case\tarm\tproof\t%s\n' "${keys// /$'\t'}" > "$out/results.tsv"
sha256sum -- "$bin" "$here/benchmark-r13-panel-check.sh" "$here/bench-json.awk" > "$out/inputs.sha256"
for d in d1 d3 d4; do
    (cd "$panel/$d" && sha256sum --quiet -c SHA256SUMS)
    expected=$(awk -v d="$d" '$1==d{print $7"\t"$8}' "$here/../docs/atg/horizons_intervals.tsv")
    for arm in a b c ab ac; do
        src=$panel/$d/$arm
        clean=$out/$d-$arm
        mkdir "$clean"
        report=$src/RESULT.json
        sha256sum -- "$report" "$src/HISTORY.tsv" >> "$out/inputs.sha256"
        [[ $(fields "$report" history_sha256) == $(sha256sum < "$src/HISTORY.tsv" | cut -d' ' -f1) ]] || die 'history hash'
        [[ $(fields "$report" history_frames) == 1 ]] || die 'unexpected frame count'
        flag=--certificate
        if [[ -f $src/JOIN.txt ]]; then
            flag=--joint
            cp -- "$src/JOIN.txt" "$clean/"
            for i in 0 1; do
                mkdir "$clean/part-$i"
                cp -- "$src/part-$i"/{source.pb,proof.txt} "$clean/part-$i/"
            done
        else
            cp -- "$src"/{proof.txt,source.pb} "$clean/"
            if [[ -f $src/plan.txt ]]; then cp -- "$src/plan.txt" "$clean/"; fi
            if [[ $arm == ab || $arm == ac ]]; then
                [[ $(fields "$report" allow_single) == true && $(fields "$report" sole_part) =~ ^[01]$ ]] || die 'one-sided metadata'
            fi
        fi
        PATH=/nonexistent "$bin" verify "$flag" "$clean" --seconds 1200 --verify-work 120000000000 --memory-mib 4096 > "$clean/replay.json"
        [[ $(fields "$clean/replay.json" 'verified lower_bound upper_bound') == "$(fields "$report" 'verified lower_bound upper_bound')" &&
           $(fields "$report" verified) == true &&
           $(fields "$clean/replay.json" 'observations_sha256 reference_sha256') == "$expected" ]] || die "verification mismatch $d/$arm"
        info=$(fields "$report" "$keys")
        printf '%s\t%s\t%s\t%s\n' "$d" "$arm" "${flag#--}" "$info" | tee -a "$out/results.tsv"
    done
done
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
