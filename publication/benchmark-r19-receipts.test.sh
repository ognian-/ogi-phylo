#!/usr/bin/env bash
# Synthetic nominations only. This exercises the selection rules without
# invoking the verifier or touching a benchmark archive.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
nominate() {
    local report
    mkdir -p -- "$1"
    printf '{"verified":true,"lower_available":true,"upper_available":true,"lower_bound":%d,"upper_bound":%d,"gap":%d}\n' \
        "$2" "$3" "$(($3-$2))" > "$1/RESULT.json"
    case $1 in
        d1/*) report=checked.json ;;
        lineage/*) report=replay.json ;;
        d4/*) report=verified.json ;;
        d10/*) report=replayed.json ;;
        comparison/*|graft/*) report=verify.json ;;
        *) return ;;
    esac
    for file in "$1"/{proof.txt,source.pb} "${1%/run}/$report"; do echo fixture > "$file"; done
}
select_rows() { "$here/benchmark-r19-receipts.sh" list . > selection; }
select_rows
[[ $(wc -l < selection) == 12 && $(grep -c retained selection) == 11 ]]
nominate cold/d3/solution/certificate 8010 9364
nominate repeat/d3/solution/certificate 8011 9364
nominate d1/classic-fit-dual/run 11001 11870
nominate d1/prepared-depth/run 11000 11870
nominate d1/classic-old-cold-shapes/run 11003 11870
nominate lineage/menu/run 11002 11870
nominate d4/transfer/atg-paid/run 11059 14227
nominate d4/transfer/atg-late-paid/run 11059 14227
nominate d4/forks/dual3/merge/run 11052 14227
nominate d4/forks/split/merge/run 11052 14227
echo 'refit --out /archive/d4/forks/dual3/merge/run' > d4/forks/split/merge/produce.cmd
nominate d10/structure604/a/run 621 629
nominate d10/longer/b/run 620 629
nominate d10/fixture/a/run 629 629
nominate graft/certify-dc/run 52783 59421
nominate graft/certify-old/run 52783 59420
nominate cold/Startmat/solution/certificate 52783 59424
nominate comparison/certify-dc/run 52783 59422
mkdir -p d1/classic-old-transfer/run
echo 2 > d1/classic-old-transfer/producer.exit
echo 1 > d1/classic-fit-dual.code
echo 3 > d1/classic-fit-dual/producer.exit
select_rows
[[ $(row selection d1) == "$(tab d1 lineage/menu/run 11002 11870 d1/classic-old-cold-shapes/run 11003 11870)" ]]
[[ $(row selection d3) == "$(tab d3 repeat/d3/solution/certificate 8011 9364 - - -)" ]]
[[ $(row selection d4) == "$(tab d4 d4/forks/dual3/merge/run 11052 14227 d4/transfer/atg-paid/run 11059 14227)" ]]
[[ $(row selection d10) == "$(tab d10 d10/longer/b/run 620 629 d10/structure604/a/run 621 629)" ]]
[[ $(row selection Startmat) == "$(tab Startmat cold/Startmat/solution/certificate 52783 59424 comparison/certify-dc/run 52783 59422)" ]]
nominate postpair/issue/run 52783 59405
select_rows
[[ $(row selection Startmat | cut -f5) == comparison/certify-dc/run ]]
mkdir postpair/verify
echo verified > postpair/verify/stdout
echo sealed > postpair/SHA256SUMS
select_rows
[[ $(row selection Startmat) == "$(tab Startmat cold/Startmat/solution/certificate 52783 59424 postpair/issue/run 52783 59405)" ]]
nominate postpair/issue/run 52782 59404
select_rows
[[ $(row selection Startmat | cut -f5) == comparison/certify-dc/run ]]
nominate cold/d3/solution/certificate 8012 9365
nominate d4/recover-both/seed-atg-late/run 11060 14227
select_rows
[[ $(row selection d3 | cut -f2) == repeat/d3/solution/certificate ]]
[[ $(row selection d4 | cut -f5,6) == "$(tab d4/recover-both/seed-atg-late/run 11060)" ]]
"$here/benchmark-r19-extra.sh" audit . > attempts
[[ $(row attempts d1 d1-classic-fit-dual | cut -f5-7) == "$(tab recorded 3 1)" ]]
[[ $(row attempts d1 d1-classic-old-transfer | cut -f5,6) == "$(tab failed 2)" ]]
[[ $(row attempts d4 d4-forks-split-merge | cut -f5) == shared ]]
[[ $(row attempts d4 d4-forks-split-merge | cut -f8) == d4/forks/dual3/merge/run ]]
"$here/benchmark-r19-extra.sh" list . > controls
if grep -Eq 'fixture|split-merge|classic-old-transfer' controls; then die 'included ineligible trial'; fi
for arm in dc old; do
    [[ $(row controls Startmat "graft-certify-$arm" | cut -f4) == assisted ]]
done
echo changed > d4/forks/split/merge/run/source.pb
if select_rows > /dev/null 2> error; then die 'accepted changed fork copy'; fi
grep -q 'changed shared stage' error
echo fixture > d4/forks/split/merge/run/source.pb
nominate d10/structure604/a/run 630 629
if select_rows 2> error; then die 'accepted reversed interval'; fi
grep -q 'incomplete nomination d10/structure604' error
