#!/usr/bin/env bash
# Retrospective one-step pricing confirmation for d3 direct. Only the
# omitted recipes are extracted from the sibling full trajectory.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 4 )) || die 'usage: supplement BIN R15_ARCHIVE TRIAL_ROOT NEW_REPORT'
bin=$(realpath -e -- "$1")
verify=$(realpath -e -- "$2/final/install/bin/larch3")
prior=$(realpath -e -- "$3/d3/4-direct/run")
other=$(realpath -e -- "$3/d3/4-all/run")
mkdir -- "$4"
cd -- "$4"
sha256sum -- "$bin" "$verify" "$prior"/{RESULT.json,source.pb,HISTORY.tsv,discovery.bin,proof.txt} \
    "$other"/{RESULT.json,HISTORY.tsv} "$here"/benchmark-r1{5-forecast-cover,4-forecast-reader,3-forecast-data}.hpp \
    "$here"/benchmark-r16-depth-supplement.{sh,cpp} "$here"/benchmark-r15-prices-export.cpp > inputs.sha256
[[ $(digest "$verify") == 14a4e98171742637db43e7c7d7cef3e0243767f513e2c93cc8a85779a2b5676e ]] || die 'verifier mismatch'
[[ $(digest "$prior/proof.txt") == "$(row "$here/R16-depth.tsv" d3 4-direct | cut -f33)" ]] || die 'wrong direct proof'
for d in "$prior" "$other"; do
    [[ $(fields "$d/RESULT.json" 'verified history_sha256') == "$(tab true "$(digest "$d/HISTORY.tsv")")" ]] || die 'history mismatch'
done
g++ -std=c++20 -O1 -Wall -Wextra "$here/benchmark-r16-depth-supplement.cpp" -o select
g++ -std=c++20 -O1 -Wall -Wextra "$here/benchmark-r15-prices-export.cpp" -o export
# Generate a catalog stream for the exporter, never a pricing history.
# Filtering on the complete equation is rechecked by the C++ auditor.
awk -F'\t' '
BEGIN {OFS="\t"}
$1=="R" {
  if(NF!=11||$3!=0)exit 1
  key=$7 SUBSEP $8 SUBSEP $9
  if(NR==FNR) {
    known[key]=1
    if($4~/^p/&&"p" np++!=$4)exit 1
  } else if($2==1 && !(key in known)) {
    if($4!~/^p/||$5!=3||$8!=1||$10!="-")exit 1
    print "p" np,$4 >"original.tsv"
    $2=2
    $4="p" np++
    print
  }
}' "$prior/HISTORY.tsv" "$other/HISTORY.tsv" > extra.tsv
./select "$prior/HISTORY.tsv" extra.tsv > chosen.txt
sed '$d' "$prior/HISTORY.tsv" > offers.tsv
printf 'F\t2\t0\t0\t0\t1\t0\t0\t0\t0\t1\n' >> offers.tsv
cat extra.tsv >> offers.tsv
printf 'E\t3\n' >> offers.tsv
./export offers.tsv 2 chosen.txt expanded.bank map.tsv > extent.tsv
read -r np cuts extra candidates <extent.tsv
(( np+cuts == 43074 && extra == 26 && candidates == 300 )) || die 'wrong supplement'
sha256sum -- inputs.sha256 extra.tsv original.tsv chosen.txt offers.tsv expanded.bank map.tsv extent.tsv > generated.sha256
cmd=("$bin" refit --fast --history --resume "$prior" --append "$PWD/expanded.bank" --out "$PWD/run"
    --work 180000000000 --verify-work 120000000000 --seconds 1200 --memory-mib 4096)
printf '%q ' PATH=/nonexistent "${cmd[@]}" > cmd.sh
echo >> cmd.sh
PATH=/nonexistent "${cmd[@]}" > stdout.json 2> stderr || { cat stderr >&2; exit 1; }
cmp stdout.json run/RESULT.json
[[ $(fields stdout.json 'verified converged limited violations rounds history_frames final_rows history_sha256') == \
    "$(tab true true false 0 0 1 43100 "$(digest run/HISTORY.tsv)")" ]] || die 'fit mismatch'
mkdir replay
cp run/{proof.txt,source.pb} replay/
PATH=/nonexistent "$verify" verify --certificate replay --verify-work 120000000000 --seconds 1200 --memory-mib 4096 > checked.json
identity=$(row "$here/../docs/atg/horizons_intervals.tsv" d3 | cut -f7,8)
[[ $(fields checked.json 'verified lower_bound upper_bound observations_sha256 reference_sha256 proof_sha256') == \
   "$(tab "$(fields stdout.json 'verified lower_bound upper_bound')" "$identity" "$(digest run/proof.txt)")" ]] || die 'receipt mismatch'
./select "$prior/HISTORY.tsv" extra.tsv run/HISTORY.tsv > coverage.tsv
read -r prior_work prior_verify < <(fields "$prior/RESULT.json" 'work verify_work')
read -r work verify_work < <(fields stdout.json 'work verify_work')
stats='prior lower_bound upper_bound numerator denominator final_rows pivots work verify_work peak_bytes'
{
    tab case omitted cells admitted paid remaining prior_cap next_cap scale $stats total_incl_checks replay_work proof_sha256
    tab d3 "$(cat coverage.tsv)" "$(fields stdout.json "$stats")" \
        "$((prior_work+prior_verify+work+verify_work))" "$(fields checked.json 'verify_work proof_sha256')"
} | tee result.tsv
sha256sum --quiet -c inputs.sha256 generated.sha256
checksums > SHA256SUMS
