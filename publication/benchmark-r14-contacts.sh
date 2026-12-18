#!/usr/bin/env bash
# Paired full refits first. Only inspect the historical BANK1 once both
# append-only banks have been sealed and their proofs replayed.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-contacts: $*" >&2; exit 1; }
(( $# == 5 || $# == 6 )) || die 'usage: benchmark-r14-contacts.sh R12 R13 ATG_RESUME BINARY DIR [collect]'
mode=${6:-run}
[[ $mode == run || $mode == collect ]] || die 'unexpected experiment mode'
here=$(cd "$(dirname "$0")" && pwd)
old=$(realpath -e -- "$1/portfolio")
prior=$(realpath -e -- "$2/final/install/bin/larch3")
parent=$old/trials/d1/retained/portfolios/run
bin=$(realpath -e -- "$4")
hash() { sha256sum < "$1" | cut -d' ' -f1; }
[[ $(hash "$parent/source.pb") == a035ef1e5a6b4e2b40b92634bb5926d1a556e4b2e977af0e0aafab1f2edafd4f &&
   $(hash "$parent/proof.txt") == 94c79f9a41dbd0c74dd2fa53e574d9b8d2fa3fdf16114d2ac7b51cdf11866bd5 &&
   $(hash "$parent/discovery.bin") == c0f6f60cd337e5f1b105561f9fdfe3991a35c2cb03eaa941d19ccccbfdc2df38 ]] ||
  die 'incorrect d1 parent'
if [[ $mode == run ]]; then mkdir -- "$5"; fi
dest=$(realpath -e -- "$5")
[[ ! -e $dest/frozen.sha256 ]] || die 'need a fresh destination'
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
limits=(--verify-work 120000000000 --seconds 1800 --memory-mib 4096)
treatment=contacts
rounds=2
for arm in control contacts one; do
    if [[ $arm == one ]]; then
        if [[ $treatment != one ]]; then break; fi
        rounds=1
    fi
    d=$dest/$arm
    args=(refit --resume "$parent" --history --rounds "$rounds" --work 200000000000 "${limits[@]}" --projections)
    tool=$prior
    if [[ $arm != control ]]; then tool=$bin; args+=(--contacts); fi
    cmd=("$tool" "${args[@]}" --out "$d/run")
    if [[ $mode == run ]]; then
        mkdir "$d"
        printf '%q ' "${cmd[@]}" > "$d/producer.cmd"
        echo >> "$d/producer.cmd"
        sha256sum -- "$tool" "$parent"/{source.pb,proof.txt,discovery.bin} > "$d/inputs.sha256"
        TIMEFORMAT='%3R %3U %3S'
        { time PATH=/nonexistent "${cmd[@]}" > "$d/result.json" 2> "$d/producer.stderr"; } 2> "$d/producer.time" ||
            [[ $arm == contacts ]] || die "producer failed on $arm"
    fi
    { printf '%q ' "${cmd[@]}"; echo; } | cmp - "$d/producer.cmd"
    sha256sum --check "$d/inputs.sha256"
    if [[ $arm == contacts && ! -e $d/run && ! -s $d/result.json ]]; then
        grep -Fxq 'larch3: refit or verification limit reached' "$d/producer.stderr" || die 'unexpected failure'
        echo 'Two-round treatment hit a limit. Keep the failed attempt and check one fresh round.' >&2
        treatment=one
        continue
    fi
    cmp "$d/result.json" "$d/run/RESULT.json"
    [[ $(fields "$d/result.json" 'verified fast history projections hint_vectors') == $'true\tfalse\ttrue\ttrue\t8' &&
       $(fields "$d/result.json" rounds) -eq $rounds &&
       $(fields "$d/result.json" hint_scans) -eq $rounds &&
       $(fields "$d/result.json" history_frames) -eq $((rounds + 1)) &&
       $(fields "$d/result.json" work) -le 200000000000 &&
       $(fields "$d/result.json" hint_offered) -le $((rounds * 2048)) &&
       $(fields "$d/result.json" verify_work) -le 120000000000 &&
       $(fields "$d/result.json" history_sha256) == $(hash "$d/run/HISTORY.tsv") ]] || die "incomplete run $arm"
    awk '$2==0 && ($1=="M" || $1=="D")' "$d/run/HISTORY.tsv" > "$d/opening.tsv"
done
cmp "$dest/control/opening.tsv" "$dest/$treatment/opening.tsv"
[[ $(fields "$dest/$treatment/result.json" contacts) == true ]] || die 'contacts disabled'
if [[ $treatment == one && -e $dest/contacts/first-history.partial ]]; then
    capture=$dest/contacts/first-history.partial
    cmp -n "$(wc -c < "$capture")" "$capture" "$dest/one/run/HISTORY.tsv"
fi
(
    cd "$dest"
    arms=(contacts control)
    if [[ $treatment == one ]]; then arms+=(one); fi
    for file in producer.cmd producer.stderr inputs.sha256 result.json; do
        for arm in "${arms[@]}"; do sha256sum -- "$arm/$file"; done
    done
    sha256sum -- control/run/* "$treatment"/run/*
) > "$dest/frozen.sha256"
keys='prior initial_packing_lower lower_bound upper_bound target_rows final_rows added new_paid numerator denominator rounds generation_work pricing_work round_pricing_work work verify_work peak_bytes elapsed_ns'
hints='hint_vectors hint_work hint_scans hint_offered hint_triples hint_weighted hint_pairs hint_novel hint_limited hint_paid'
counters='contact_edges contact_rare contact_anchors contact_wedges contact_facets contact_alternate contact_consensus contact_finalists contact_emitted contact_work'
printf 'arm\t%s\n' "${keys// /$'\t'}" > "$dest/results.tsv"
printf 'arm\t%s\n' "${hints// /$'\t'}" > "$dest/projections.tsv"
printf '%s\n' "${counters// /$'\t'}" > "$dest/contacts.tsv"
fields "$dest/$treatment/result.json" "$counters" >> "$dest/contacts.tsv"
for arm in control "$treatment"; do
    d=$dest/$arm
    mkdir "$d/replay"
    cp "$d/run"/{source.pb,proof.txt} "$d/replay/"
    PATH=/nonexistent "$prior" verify --certificate "$d/replay" "${limits[@]}" > "$d/replay.json"
    [[ $(fields "$d/result.json" 'verified lower_bound upper_bound') == $(fields "$d/replay.json" 'verified lower_bound upper_bound') &&
       $(fields "$d/replay.json" observations_sha256) == bff2e7afed3f381bfd43e59f2bd0f862ce664f7d432dea74ed24771ccb7bbbc6 &&
       $(fields "$d/replay.json" reference_sha256) == 8d41bcc69d254a3b87a7981adc23195f299500afb56d512ba64848f43587ea2c &&
       $(fields "$d/replay.json" proof_sha256) == $(hash "$d/run/proof.txt") ]] || die "verification failed for $arm"
    printf '%s\t%s\n' "$arm" "$(fields "$d/result.json" "$keys")" >> "$dest/results.tsv"
    printf '%s\t%s\n' "$arm" "$(fields "$d/result.json" "$hints")" >> "$dest/projections.tsv"
done
bank=$(realpath -e -- "$3/points/merged/bank.txt")
src=$here/benchmark-r13-projections-audit.cpp
sha256sum -- "$old"/{support.cpp,historical_q.tsv} "$src" "$bank" > "$dest/audit-inputs.sha256"
g++ -std=c++17 -O2 "$old/support.cpp" -o "$dest/support"
g++ -std=c++17 -O2 "$src" -o "$dest/audit"
for arm in control "$treatment"; do
    d=$dest/$arm
    (cd "$old" && "$dest/support" d1 "$parent/discovery.bin" retained "$arm" "$d/run/discovery.bin") > "$d/support.tsv"
    if [[ $arm != one ]]; then
        "$dest/audit" "$d/run/HISTORY.tsv" "$old/historical_q.tsv" "$bank" > "$d/audit.tsv"
    fi
done
awk 'FNR==1 && NR!=1{next} {print}' "$dest/control/support.tsv" "$dest/$treatment/support.tsv" > "$dest/support.tsv"
(cd "$dest" && sha256sum --check frozen.sha256 && sha256sum -- *.tsv *.sha256 control/{*.json,*.tsv} \
    "$treatment"/{*.json,*.tsv} > SHA256SUMS)
cat "$dest"/{results,projections,contacts}.tsv
