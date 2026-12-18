#!/usr/bin/env bash
# Read-only diagnostic of R16 resumes of native cold output. Verify the
# proof chain labels and recorded work. No new solve or replay here.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 1 )) || die 'usage: stages R16_ARCHIVE'
r=$(realpath -e -- "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
tab case stage policy before lower work verify_work restored saved passes startup_rows state_rows \
    first_n first_d second_n second_d last_n last_d proof_sha256
for id in d1 d3 d4; do
    path=$r/extend-$id
    read -r _ _ _ before floor _ _ n winner _ _ total verification old _ final < \
        <(row "$here/R16-resume.tsv" "extend-$id")
    [[ $(fields "$path/RUN.json" 'resume proof_stages winner work verify_work') == \
       "$(tab true "$n" "$winner" "$total" "$verification")" &&
       $(digest "$path/evidence/proof.txt") == "$old" ]] || die 'wrong campaign'
    # RUN writes the flat stage objects in a final campaign array.
    sed -E 's/^.*"campaign":\[//;s/\]\}$//;s/\},\{/}\n{/g' "$path/RUN.json" > "$tmp/stages"
    [[ $(wc -l < "$tmp/stages") == "$n" ]] || die 'wrong stage count'
    for ((i=0;i<n;++i)); do
        sed -n "$((i+1))p" "$tmp/stages" > "$tmp/stage"
        read -r index policy lower work check restored saved < \
            <(fields "$tmp/stage" 'stage policy lower work verify_work restored saved')
        stage=$path/step-$i
        if ((i==winner)); then stage=$path/certificate; fi
        log=$stage/RESULT.json
        now=$(digest "$stage/proof.txt")
        if ((i==winner)); then [[ $now == "$final" ]] || die 'winner mismatch'; fi
        [[ $i == "$index" &&
           $(fields "$log" 'verified lower_bound work verify_work prior_proof_sha256 proof_sha256') == \
           "$(tab true "$lower" "$work" "$check" "$old" "$now")" ]] || die "stage mismatch $id $i"
        sed -E 's/^.*"discovery"://;s/\}$//' "$log" > "$tmp/discovery"
        detail='restored checkpointed passes startup_rows state_rows first_pack_n first_pack_d second_pack_n second_pack_d last_pack_n last_pack_d'
        values=$(fields "$tmp/discovery" "$detail")
        [[ $(cut -f1-2 <<<"$values") == "$(tab "$restored" "$saved")" ]] || die 'status mismatch'
        tab "$id" "$i" "$policy" "$before" "$lower" "$work" "$check" "$values" "$now"
        old=$now
        before=$lower
    done
    [[ $before == "$floor" && $old == "$final" ]] || die 'final mismatch'
done
