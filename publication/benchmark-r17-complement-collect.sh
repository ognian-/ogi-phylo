#!/usr/bin/env bash
# Audit the eight matched producer reports and the two restricted
# exchange cubes. Inputs are never copied into any native search.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r17-complement-collect: $*" >&2; exit 1; }
(( $# == 4 )) || die "usage: $0 R15_ARCHIVE R16_ARCHIVE R17_RUNS NEW_DIR"
here=$(cd -- "$(dirname -- "$0")" && pwd)
r15=$(realpath -e -- "$1")
r16=$(realpath -e -- "$2")
root=$(realpath -e -- "$3")
mkdir -- "$4"
out=$(realpath -e -- "$4")
sha() { sha256sum < "$1" | cut -d' ' -f1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
fields() { gawk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
discovery() { fields <(sed 's/^.*"discovery"://;s/}$//' "$1") "$2"; }
portfolios() { fields <(sed 's/^.*"portfolios"://;s/}}$//' "$1") "$2"; }
basic='starter_lower lower_bound upper_bound work verify_work peak_bytes'
round='startup_rows startup_work startup_pivots first_round_work first_round_pivots first_pack_n first_pack_d state_rows'
counts='release_calls release_work release_pairs release_zero release_neutral release_gains release_added release_paid release_limited release_saved incidence_added'
tab track arm $basic $round $counts replay_work proof_sha256 state_sha256 > "$out/summary.tsv"
old=$r15/contact/complements/run
hist=$old/HISTORY.tsv
prior=$r16/complement/d1-control/run/proof.txt
sha256sum -- "$old/proof.txt" "$hist" "$prior" "$here"/benchmark-r17-complement{.sh,-collect.sh,-audit.awk} > "$out/inputs.sha256"
for track in d1 cold-d1 cold-d3 cold-d4; do
    if [[ $track == d1 ]]; then
        parent=$old
        cap=60000000000
    else
        parent=$r16/cold/${track#cold-}/solution/certificate
        cap=30000000000
    fi
    cmp "$root/$track-control/inputs.sha256" "$root/$track-release/inputs.sha256"
    for arm in control release; do
        dir=$root/$track-$arm
        sha256sum -c --quiet "$dir/inputs.sha256"
        prod=$dir/producer.json
        replay=$dir/replay.json
        [[ $(cat "$dir/producer.code") == 3 && $(cat "$dir/replay.code") == 0 ]] || die "$dir status"
        cmp "$prod" "$dir/run/RESULT.json"
        cmp "$dir/run/source.pb" "$dir/audit/source.pb"
        cmp "$dir/run/proof.txt" "$dir/audit/proof.txt"
        cmp "$parent/source.pb" "$dir/run/source.pb"
        sha256sum -- "$prod" "$replay" "$dir"/run/{source.pb,proof.txt,discovery.bin} "$dir"/*.cmd >> "$out/inputs.sha256"
        [[ $(fields "$prod" 'status verified prior_proof_sha256') == "$(tab bounded true "$(sha "$parent/proof.txt")")" ]] || die "$dir parent"
        [[ $(fields "$replay" 'status verified') == "$(tab verified true)" ]] || die "$dir replay"
        identities='lower_bound upper_bound observations_sha256 reference_sha256'
        [[ $(fields "$prod" "$identities") == "$(fields "$replay" "$identities")" ]] || die "$dir endpoints"
        h=$(sha "$dir/run/proof.txt")
        s=$(sha "$dir/run/discovery.bin")
        for file in "$prod" "$replay"; do
            [[ $(fields "$file" 'proof_sha256 source_sha256') == "$(tab "$h" "$(sha "$parent/source.pb")")" ]] || die "$dir receipt"
            (( $(fields "$file" verify_work) <= 120000000000 && $(fields "$file" peak_bytes) <= 4294967296 )) || die "$dir budget"
        done
        (( $(fields "$prod" work) <= cap )) || die "$dir work limit"
        [[ $(discovery "$prod" 'restored passes interrupted_round checkpointed') == "$(tab true 1 false true)" ]] || die "$dir incomplete"
        if [[ $arm == control ]]; then
            [[ $(portfolios "$prod" release_calls) == 0 ]] || die "$dir unexpected switch"
            saved=$(discovery "$prod" 'startup_rows startup_work startup_pivots')
            control_work=$(fields "$prod" work)
        else
            [[ $(portfolios "$prod" release_calls) == 1 && $(discovery "$prod" 'startup_rows startup_work startup_pivots') == "$saved" ]] ||
                die "$dir inconsistent opening"
            if [[ $(portfolios "$prod" release_added) == 0 ]]; then
                cmp "$root/$track-control/run/discovery.bin" "$dir/run/discovery.bin"
                cmp "$root/$track-control/run/proof.txt" "$dir/run/proof.txt"
                (( $(fields "$prod" work) == control_work + $(portfolios "$prod" release_work) )) || die "$dir fallback accounting"
            fi
        fi
        tab "$track" "$arm" $(fields "$prod" "$basic") $(discovery "$prod" "$round") $(portfolios "$prod" "$counts") \
            "$(fields "$replay" work)" "$h" "$s" >> "$out/summary.tsv"
    done
done
[[ $(fields "$old/RESULT.json" history_sha256) == "$(sha "$hist")" ]] || die 'history pin'
[[ $(sha "$prior") == ed689927ab8b39ee137e814ba8cc0c6ae05a8d822402208f33c25af0ae040fdc ]] || die 'R16 proof pin'
gawk -f "$here/benchmark-r17-complement-audit.awk" "$hist" "$old/proof.txt" "$prior" > "$out/r16.tsv"
gawk -f "$here/benchmark-r17-complement-audit.awk" "$hist" "$old/proof.txt" "$root/d1-release/run/proof.txt" > "$out/r17.tsv"
(cd "$out" && sha256sum -- *.tsv inputs.sha256 > SHA256SUMS)
cat "$out"/{summary,r16,r17}.tsv
