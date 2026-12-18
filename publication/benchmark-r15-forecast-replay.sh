#!/usr/bin/env bash
# Independent old verifier sees only proof and source. Also map each
# numerical packing and rationalized dual onto all four selected menus.
set -euo pipefail
export LC_ALL=C
(( $# >= 4 )) || { echo 'usage: replay VERIFIER WORK NEW_DIR MENU-ARM...' >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
t=$(realpath -e -- "$2")
mkdir -- "$3"
out=$(realpath -e -- "$3")
shift 3
sha(){ sha256sum <"$1" | cut -d' ' -f1; }
fields(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
header(){ local IFS=$'\t'; printf '%s\n' "$*"; }
header case source_arm target_arm omitted_payments uncovered_rows pack_n pack_d \
    cover_ticks_if_valid gain_low >"$out/cross.tsv"
header case arm paid old_n old_d old_cap_ticks fit_n fit_d fit_cap_ticks gain_low gain_high \
    lower work verify_work elapsed_ns proof history >"$out/refits.tsv"
sha256sum -- "$bin" "$t"/{score,cross} "$here"/benchmark-r15-forecast{*.cpp,*.hpp,*.sh,*md} "$here/bench-json.awk" >"$out/inputs.sha256"
for run; do
    name=${run%-*}
    arm=${run##*-}
    fit="$t/$run"
    plan="$t/$name"
    (cd -- "$plan";sha256sum --quiet -c PLAN.sha256 inputs.sha256)
    (cd -- "$fit";sha256sum --quiet -c SHA256SUMS)
    sha256sum "$fit/SHA256SUMS" "$plan/PLAN.sha256" >>"$out/inputs.sha256"
    outdir=$out/$run
    mkdir "$outdir"
    cp "$fit"/run/{source.pb,proof.txt} "$outdir/"
    env PATH=/nonexistent "$bin" verify --certificate "$outdir" --seconds 1200 \
        --verify-work 100000000000 --memory-mib 4096 >"$out/$run.json"
    h=$(sha "$fit/run/HISTORY.tsv")
    p=$(sha "$outdir/proof.txt")
    j="$fit/run/RESULT.json"
    [[ $(fields "$j" 'verified converged limited violations history_sha256') == "$(header true true false 0 "$h")" ]]
    [[ $(fields "$out/$run.json" 'verified lower_bound upper_bound') == "$(fields "$j" 'verified lower_bound upper_bound')" ]]
    [[ $(fields "$out/$run.json" 'source_sha256 proof_sha256') == "$(header "$(sha "$outdir/source.pb")" "$p")" ]]
    stats=$(fields "$j" 'work verify_work elapsed_ns')
    (cd "$plan";"$t/cross" "$name" "$fit" "$arm") >>"$out/cross.tsv"
    result=$(cd "$plan";"$t/score" fit "$name" "$arm" "$fit")
    printf '%s\t%s\t%s\t%s\n' "$result" "$stats" "$p" "$h" >>"$out/refits.tsv"
done
cd -- "$out"
sha256sum --quiet -c inputs.sha256
sha256sum -- *.tsv *.json */proof.txt */source.pb inputs.sha256 >SHA256SUMS
