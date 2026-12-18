#!/usr/bin/env bash
# Can the all-row refit from the depth experiment still help after
# switching the producer on a cold bank? Budget is additional.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 3 || $# == 4 )) || die 'usage: benchmark-r17-depth-tail.sh BIN PARENT_DIRECTORY NEW_DIRECTORY [--extend]'
bin=$(realpath -e -- "$1")
base=$(realpath -e -- "$2")
(cd "$base" && checksums | cmp - SHA256SUMS)
rounds=1
if (( $# == 4 ));then
    [[ $4 == --extend ]] || die 'expected --extend after a checked one-round trial'
    read -r id trial _ status low _ < <(tail -1 "$base/result.tsv")
    [[ $status == checked ]] || die 'no checked parent'
    rounds=3
else
    read -r id trial _ _ _ low _ < <(tail -1 "$base/result.tsv")
fi
[[ $low == "$(fields "$base/run/RESULT.json" lower_bound)" ]] || die 'wrong parent'
[[ $id == d3 || $id == d4 ]] || die 'expected depth case'
read -r _ _ _ _ _ target _ _ named reference < <(row "$here/benchmark-r17-release.tsv" "$id")
mkdir -- "$3"
cd -- "$3"
sha256sum -- "$bin" "$base"/run/{source.pb,proof.txt,discovery.bin} > inputs.sha256
cmd=("$bin" refit --fast --history --resume "$base/run" --out "$PWD/run" --rounds "$rounds" --sweeps 4
    --work 140000000000 --verify-work 120000000000 --seconds 1200 --memory-mib 8192)
printf '%q ' env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > producer.cmd
rc=0
env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > result.json 2> stderr || rc=$?
echo "$rc" > producer.rc
sha256sum --quiet -c inputs.sha256
tab case trial lower_before status lower upper work verify_work replay_work proof_sha256 > result.tsv
if (( rc ));then
    [[ $rc == 2 && ! -e run && ! -s result.json ]] && grep -Eq 'limit reached|deadline reached' stderr || die 'unexpected failure'
    tab "$id" "$trial" "$low" limited - - - - - - >> result.tsv
else
    cmp result.json run/RESULT.json
    cmp "$base/run/source.pb" run/source.pb
    mkdir replay
    cp run/{proof.txt,source.pb} replay/
    env -i PATH=/nonexistent LC_ALL=C "$bin" verify --certificate replay --verify-work 120000000000 --seconds 900 --memory-mib 8192 > checked.json
    read -r yes lb ub obs ref proof cost < <(fields checked.json 'verified lower_bound upper_bound observations_sha256 reference_sha256 proof_sha256 verify_work')
    [[ $yes == true && $ub == "$target" && $lb -ge $low && $obs == "$named" && $ref == "$reference" &&
       $proof == "$(digest run/proof.txt)" && $(fields result.json 'verified lower_bound upper_bound sweeps') == "$(tab true "$lb" "$ub" 4)" ]] || die 'bad receipt'
    tab "$id" "$trial" "$low" checked "$lb" "$ub" "$(fields result.json 'work verify_work')" "$cost" "$proof" >> result.tsv
fi
checksums > SHA256SUMS
cat result.tsv
