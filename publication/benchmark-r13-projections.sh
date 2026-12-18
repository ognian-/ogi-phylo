#!/usr/bin/env bash
# Paired native refits first. Historical support is opened only afterwards.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-projections: $*" >&2; exit 1; }
(( $# == 3 || $# == 4 )) || die 'usage: benchmark-r13-projections.sh BINARY R12_ARCHIVE DIR [fast|collect]'
mode=${4:-full}
[[ $mode == full || $mode == fast || $mode == collect ]] || die 'unexpected experiment mode'
here=$(cd "$(dirname "$0")" && pwd)
bin=$(realpath -e -- "$1")
archive=$(realpath -e -- "$2")
old=$archive/portfolio
parent=$old/trials/d1/retained/portfolios/run
checker=$archive/larch3-rounds
hash() { sha256sum < "$1" | cut -d' ' -f1; }
[[ $(hash "$parent/source.pb") == a035ef1e5a6b4e2b40b92634bb5926d1a556e4b2e977af0e0aafab1f2edafd4f &&
   $(hash "$parent/proof.txt") == 94c79f9a41dbd0c74dd2fa53e574d9b8d2fa3fdf16114d2ac7b51cdf11866bd5 &&
   $(hash "$parent/discovery.bin") == c0f6f60cd337e5f1b105561f9fdfe3991a35c2cb03eaa941d19ccccbfdc2df38 ]] ||
  die 'incorrect d1 parent'
if [[ $mode != collect ]]; then mkdir -- "$3"; fi
dest=$(realpath -e -- "$3")
if [[ $mode == collect ]]; then
    [[ -s $dest/projections/run/HISTORY.tsv && ! -e $dest/inputs.sha256 ]] || die 'need one completed projection run'
fi
sha256sum -- "$bin" "$checker" "$parent"/{source.pb,proof.txt,discovery.bin} > "$dest/inputs.sha256"
limits=(--verify-work 120000000000 --seconds 1200 --memory-mib 4096)
for arm in projections control; do
    d=$dest/$arm
    if [[ $arm == control && $mode != fast ]]; then
        # R12 used the same parent and two ordinary feedback rounds.
        # Its original producer cap was 240B, of which it spent 47.48B.
        base=$archive/d1feedback
        [[ $(hash "$base/RESULT.json") == 598ec99395b8b45d751c20988febf7790d6f8ed46bd8ab78b380e44211dd1df2 &&
           $(hash "$base/discovery.bin") == b89dc419367c954bbb1d5cae343dd00cff217e0ab59321e6426ff6d0b3f30fa3 &&
           $(hash "$base/proof.txt") == 29f327a3750ab6203e487e4e184cb5a6ae408fe6f0ed8a2c45ee29f0edce2820 ]] ||
          die 'incorrect d1 comparator'
        sha256sum -- "$base"/{source.pb,proof.txt,discovery.bin,RESULT.json} >> "$dest/inputs.sha256"
        mkdir "$d"
        cp -a -- "$base" "$d/run"
        cp -- "$base/RESULT.json" "$d/result.json"
        cp -- "$archive/d1feedback.cmd" "$d/producer.cmd"
    else
        cmd=("$bin" refit --resume "$parent")
        if [[ $mode == fast ]]; then cmd+=(--fast); fi
        cmd+=(--history --rounds 2 --work 200000000000 "${limits[@]}")
        if [[ $arm == projections ]]; then cmd+=(--projections); fi
        cmd+=(--out "$d/run")
        if [[ $mode == collect ]]; then
            { printf '%q ' "${cmd[@]}"; echo; } | cmp - "$d/producer.cmd"
        else
            mkdir "$d"
            printf '%q ' "${cmd[@]}" > "$d/producer.cmd"
            echo >> "$d/producer.cmd"
            TIMEFORMAT='%3R %3U %3S'
            { time PATH=/nonexistent "${cmd[@]}" > "$d/result.json" 2> "$d/producer.stderr"; } 2> "$d/producer.time"
        fi
    fi
    cmp "$d/result.json" "$d/run/RESULT.json"
    cat "$d/result.json"
    mkdir "$d/replay"
    cp "$d/run"/{source.pb,proof.txt} "$d/replay/"
    PATH=/nonexistent "$checker" verify --certificate "$d/replay" "${limits[@]}" > "$d/replay.json"
done
sha256sum --check "$dest/inputs.sha256"
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
keys='prior initial_packing_lower lower_bound upper_bound target_rows final_rows added new_paid numerator denominator rounds generation_work pricing_work round_pricing_work work verify_work peak_bytes elapsed_ns'
extra='hint_vectors hint_work hint_scans hint_offered hint_triples hint_weighted hint_pairs hint_novel hint_limited hint_paid'
printf 'arm\t%s\n' "${keys// /$'\t'}" > "$dest/results.tsv"
printf '%s\n' "${extra// /$'\t'}" > "$dest/projections.tsv"
fields "$dest/projections/result.json" "$extra" >> "$dest/projections.tsv"
for arm in projections control; do
    d=$dest/$arm
    [[ $(fields "$d/result.json" 'verified lower_bound upper_bound') == $(fields "$d/replay.json" 'verified lower_bound upper_bound') &&
       $(fields "$d/replay.json" verified) == true &&
       $(fields "$d/replay.json" observations_sha256) == bff2e7afed3f381bfd43e59f2bd0f862ce664f7d432dea74ed24771ccb7bbbc6 &&
       $(fields "$d/replay.json" reference_sha256) == 8d41bcc69d254a3b87a7981adc23195f299500afb56d512ba64848f43587ea2c &&
       $(fields "$d/replay.json" proof_sha256) == $(hash "$d/run/proof.txt") &&
       $(fields "$d/result.json" rounds) == 2 &&
       $(fields "$d/result.json" work) -le 200000000000 &&
       $(fields "$d/result.json" verify_work) -le 120000000000 ]] || die "verification failed for $arm"
    printf '%s\t%s\n' "$arm" "$(fields "$d/result.json" "$keys")" >> "$dest/results.tsv"
done
# Read-only diagnostic on the final append-only primitive prefixes.
sha256sum -- "$old"/{support.cpp,historical_q.tsv} > "$dest/audit-inputs.sha256"
g++ -std=c++17 -O2 "$old/support.cpp" -o "$dest/support"
for arm in projections control; do
    d=$dest/$arm
    (cd "$old" && "$dest/support" d1 "$parent/discovery.bin" retained "$arm" "$d/run/discovery.bin") > "$d/support.tsv"
done
awk 'FNR==1 && NR!=1{next} {print}' "$dest"/{projections,control}/support.tsv > "$dest/support.tsv"
(cd "$dest" && sha256sum -- *.tsv *.sha256 {projections,control}/{*.json,run/*} > SHA256SUMS)
