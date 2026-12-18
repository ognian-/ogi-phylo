#!/usr/bin/env bash
# A recorded integer witness can be audited without the offline proposer.
set -euo pipefail
export LC_ALL=C
(( $# >= 6 )) || { echo 'usage: exact R15 ROOT CPU NEW_DIR generate|WITNESS_DIR all [SUBSETS...]' >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
e=$(realpath -e -- "$1")
d=$(realpath -e -- "$2")
taskset -cp "$3" $$ >/dev/null
mkdir -- "$4"
o=$(realpath -e -- "$4")
mode=$5
if [[ $mode != generate ]]; then mode=$(realpath -e -- "$mode"); fi
[[ $6 == all ]]
shift 5
fields(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
cd -- "$o"
mkdir exact
sha256sum -- "$here"/benchmark-r16-forecast-{union.cpp,exact.sh} "$here"/benchmark-r15-{contact-verify.cpp,forecast-score.cpp,forecast-cover.hpp} \
    "$e"/contact/exact/{mixed.dual,recover.mjs} "$e/contact/complements/run/HISTORY.tsv" "$d/escape/choices.sha256" > inputs.sha256
(cd "$d/escape"; sha256sum --quiet -c catalog.sha256 inputs.sha256 choices.sha256)
cp "$d/escape"/{OLD.tsv,BATCH.tsv,*.txt} .
"${CXX:-g++}" -std=c++20 -Wall -Wextra -O1 "$here/benchmark-r16-forecast-union.cpp" -o audit
printf 'arm\trows\tcharge_n\tcharge_d\twork\tverify_work\telapsed_ns\tsha256\thistory_sha256\n' > refits.tsv
for arm;do
    fit=$d/$arm
    (cd -- "$fit";sha256sum --quiet -c SHA256SUMS)
    sha256sum -- "$fit/SHA256SUMS" >>inputs.sha256
    history=$fit/run/HISTORY.tsv
    if [[ $mode == generate ]]; then
        node "$e/contact/exact/recover.mjs" "$history" "$arm" "exact/$arm.dual" >"exact/$arm.log"
    else
        cp -- "$mode/$arm.dual" "exact/$arm.dual"
    fi
    mkdir -p "$arm/run"
    cp -- "$fit/run/HISTORY.tsv" "$arm/run/"
    printf '%s\t%s\t%s\t%s\n' "$arm" "$(fields "$fit/log.json" 'final_rows numerator denominator work verify_work elapsed_ns')" \
      "$(sha256sum <"exact/$arm.dual"|cut -d' ' -f1)" "$(sha256sum <"$history"|cut -d' ' -f1)" >>refits.tsv
done
./audit "$o" "$e" "$@"
sha256sum --quiet -c inputs.sha256
sha256sum -- inputs.sha256 audit *.tsv *.txt exact/*.dual */run/HISTORY.tsv >SHA256SUMS
