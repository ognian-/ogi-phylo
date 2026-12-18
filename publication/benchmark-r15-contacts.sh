#!/usr/bin/env bash
# Run both menus before opening any historical paid panel. Optional
# arbitrary-precision witnesses are read only after the pair is sealed.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r15-contacts: $*" >&2; exit 1; }
(( $# >= 5 && $# <= 7 )) || die 'usage: benchmark-r15-contacts.sh BINARY R12 R13 R14 DEST [WITNESS_DIR] [collect]'
here=$(cd "$(dirname "$0")" && pwd)
bin=$(realpath -e -- "$1")
old=$(realpath -e -- "$2/portfolio")
prior=$(realpath -e -- "$3/final/install/bin/larch3")
control=$(realpath -e -- "$4/contact/control/run/HISTORY.tsv")
parent=$old/trials/d1/retained/portfolios/run
mode=${7:-run}
[[ $mode == run || $mode == collect ]] || die 'unknown mode'
if [[ $mode == run ]]; then mkdir -- "$5"; fi
dest=$(realpath -e -- "$5")
hash() { sha256sum < "$1" | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
[[ $(hash "$parent/discovery.bin") == c0f6f60cd337e5f1b105561f9fdfe3991a35c2cb03eaa941d19ccccbfdc2df38 &&
   $(hash "$control") == 309dd0adeb308d7db58d832fa83471b1362a9a5abe166e0f8da131cab1d0f5a6 ]] || die 'incorrect d1 opening'
limits=(--verify-work 120000000000 --seconds 1800 --memory-mib 4096)
for arm in mixed complements; do
    d=$dest/$arm
    cmd=("$bin" refit --resume "$parent" --history --rounds 1 --work 200000000000 "${limits[@]}" --projections --mixed)
    if [[ $arm == complements ]]; then cmd+=(--complements); fi
    cmd+=(--out "$d/run")
    if [[ $mode == run ]]; then
        mkdir "$d"
        { printf '%q ' "${cmd[@]}"; echo; } > "$d/producer.cmd"
        sha256sum -- "$bin" "$parent"/{source.pb,proof.txt,discovery.bin} > "$d/inputs.sha256"
        PATH=/nonexistent "${cmd[@]}" > "$d/result.json" 2> "$d/producer.stderr"
    fi
    { printf '%q ' "${cmd[@]}"; echo; } | cmp - "$d/producer.cmd"
    sha256sum --check "$d/inputs.sha256"
    cmp "$d/result.json" "$d/run/RESULT.json"
    [[ $(fields "$d/result.json" 'verified fast history rounds mixed hint_pairs hint_triples') == $'true\tfalse\ttrue\t1\ttrue\t1360\t688' &&
       $(fields "$d/result.json" work) -le 200000000000 &&
       $(fields "$d/result.json" verify_work) -le 120000000000 &&
       $(fields "$d/result.json" history_sha256) == $(hash "$d/run/HISTORY.tsv") ]] || die "bad run $arm"
    awk '$2==0 && ($1=="M" || $1=="D" || $1=="F")' "$d/run/HISTORY.tsv" > "$d/opening.tsv"
done
cmp "$dest"/{mixed,complements}/opening.tsv
awk '$2==0 && ($1=="M" || $1=="D" || $1=="F")' "$control" | cmp - "$dest/mixed/opening.tsv"
(cd "$dest" && sha256sum -- {mixed,complements}/{producer.cmd,inputs.sha256,result.json,run/*} > frozen.sha256)
keys='lower_bound upper_bound final_rows added new_paid generation_work round_pivots round_pricing_work work verify_work peak_bytes'
extra='hint_pairs hint_triples hint_weighted hint_novel mixed_pool mixed_vectors mixed_moves mixed_repairs mixed_cover_n mixed_cover_d mixed_selected mixed_changed mixed_work'
printf 'arm\t%s\n' "${keys// /$'\t'}" > "$dest/results.tsv"
printf 'arm\t%s\n' "${extra// /$'\t'}" > "$dest/menus.tsv"
g++ -std=c++20 -O1 -Wall -Wextra "$here/benchmark-r15-contact-verify.cpp" -o "$dest/verify"
g++ -std=c++17 -O2 "$here/benchmark-r14-contact-prices.cpp" -o "$dest/prices"
sha256sum -- "$prior" "$control" "$old/historical_q.tsv" "$here"/benchmark-r15-contact-verify.cpp > "$dest/audit-inputs.sha256"
for arm in mixed complements; do
    d=$dest/$arm
    if [[ $mode == run || ! -s $d/replay.json ]]; then
        mkdir "$d/replay"
        cp "$d/run"/{source.pb,proof.txt} "$d/replay/"
        PATH=/nonexistent "$prior" verify --certificate "$d/replay" "${limits[@]}" > "$d/replay.json"
    fi
    [[ $(fields "$d/replay.json" 'verified lower_bound upper_bound') == $(fields "$d/result.json" 'verified lower_bound upper_bound') &&
       $(fields "$d/replay.json" proof_sha256) == $(hash "$d/run/proof.txt") &&
       $(fields "$d/replay.json" source_sha256) == $(hash "$parent/source.pb") ]] || die 'replay mismatch'
    witness=()
    if [[ -n ${6:-} ]]; then
        witness=("$6/$arm.dual")
        sha256sum "${witness[@]}" >> "$dest/audit-inputs.sha256"
    fi
    "$dest/verify" "$d/run/HISTORY.tsv" "$arm" "${witness[@]}" > "$d/exact.tsv"
    awk -v arm="$arm" -f "$here/benchmark-r14-contact-support.awk" "$d/run/HISTORY.tsv" "$old/historical_q.tsv" > "$d/support.tsv"
    printf '%s\t%s\n' "$arm" "$(fields "$d/result.json" "$keys")" >> "$dest/results.tsv"
    printf '%s\t%s\n' "$arm" "$(fields "$d/result.json" "$extra")" >> "$dest/menus.tsv"
done
"$dest/prices" "$dest/mixed/run/HISTORY.tsv" "$dest/complements/run/HISTORY.tsv" "$dest/deficits.tsv" |
    sed 's/^control/mixed/;s/^contacts/complements/' > "$dest/cross.tsv"
sed -i 's/^control/mixed/;s/^contacts/complements/;s/gap_control/gap_mixed/;s/gap_contacts/gap_complements/' "$dest/deficits.tsv"
(cd "$dest" && sha256sum --check frozen.sha256 && sha256sum -- *.tsv *.sha256 {mixed,complements}/{*.tsv,*.json} > SHA256SUMS)
cat "$dest"/{results,menus,cross}.tsv
