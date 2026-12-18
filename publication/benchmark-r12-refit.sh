#!/usr/bin/env bash
# Native fixed-bank and across-partition checks. No external LP or prices.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r12-refit: $*" >&2; exit 1; }
(( $# == 3 || $# == 4 )) || die 'usage: benchmark-r12-refit.sh BINARY ARCHIVES NEW_DIR [PORTFOLIO_RUNS]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
base=$(realpath -e -- "$2")
u=$base/larch3-activation.r4byyuCr
v=$base/larch3-banks.eLMNkfgH
o=$base/atg-resume.GAZBbePV/records/new/d4
legacy=$u/verified/install/bin/larch3
mkdir -- "$3"
dest=$(realpath -e -- "$3")
[[ -x $bin && -x $legacy ]] || die 'missing verifier'
hash() { sha256sum < "$1" | cut -d' ' -f1; }
[[ $(hash "$u/SHA256SUMS") == 0fdb9511e5fa330bedb3ec03608a8ab58a92e39af4d3aad549053f6f7cb3f57a &&
   $(hash "$v/SHA256SUMS") == a808eb50288721406aaf55f46e577decc4f58e8c689d5fb6ab1ae887cc636789 &&
   $(hash "$o/bank.txt") == a5c31d39385a781530c19782bc378a7144f55b0d91720b600857f734213f96f8 &&
   $(hash "$o/proof.txt") == bdac7f4b6acdc897e2b1f7815c9a515f8c8b4c3338fa4b7f6e79ceff645766b0 ]] ||
    die 'unexpected archived manifest or donor'
sha256sum -- "$bin" "$legacy" "$o"/{source.pb,proof.txt,bank.txt} > "$dest/inputs.sha256"
pin() {
    local root=$1 rel=$2 item want
    for item in source.pb proof.txt discovery.bin; do
        want=$(awk -v path="./$rel/$item" '$2==path{print $1}' "$root/SHA256SUMS")
        [[ $(hash "$root/$rel/$item") == "$want" ]] || die "input changed $root/$rel/$item"
        sha256sum -- "$root/$rel/$item" >> "$dest/inputs.sha256"
    done
}
pin "$v" continue-d4/run
pin "$v" banks/d4/early/run
pin "$u" completion/d1/rows/run
pin "$u" completion/d3/rows/run
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
keys='mode lower_bound upper_bound prior target_rows donor_rows shared_blocks rows final_rows active awakened paid other_paid numerator denominator rounds added other_added new_paid work verify_work peak_bytes elapsed_ns'
printf 'case\t%s\n' "${keys// /$'\t'}" > "$dest/results.tsv"
limits=(--verify-work 120000000000 --seconds 1200 --memory-mib 4096)
verify() {
    local dir=$1
    if [[ -f $dir/JOIN.txt ]]; then
        PATH=/nonexistent "$bin" verify --joint "$dir" "${limits[@]}" > "$dir/replay.json"
        for item in "$dir"/part-*; do
            PATH=/nonexistent "$legacy" verify --certificate "$item" "${limits[@]}" > "$item/replay.json"
        done
    else
        PATH=/nonexistent "$legacy" verify --certificate "$dir" "${limits[@]}" > "$dir/replay.json"
    fi
    [[ $(fields "$dir/RESULT.json" 'lower_bound upper_bound') == $(fields "$dir/replay.json" 'lower_bound upper_bound') ]] || die "replay differs for $dir"
}
refit() {
    local id=$1
    shift
    printf '%q ' "$bin" refit "$@" --out "$dest/$id" > "$dest/$id.cmd"
    echo >> "$dest/$id.cmd"
    PATH=/nonexistent "$bin" refit "$@" --out "$dest/$id" > "$dest/$id.json"
    cmp "$dest/$id.json" "$dest/$id/RESULT.json"
    verify "$dest/$id"
    printf '%s\t%s\n' "$id" "$(fields "$dest/$id.json" "$keys")" | tee -a "$dest/results.tsv"
}
for id in d1 d3; do
    refit "${id}fixed" --resume "$u/completion/$id/rows/run"
done
d4=$v/continue-d4/run
refit d4fixed --resume "$d4"
donor=(--donor "$o" --donor-bank "$o/bank.txt")
for mode in shapes transfer joint; do
    refit "d4$mode" --resume "$d4" "${donor[@]}" --mode "$mode"
done
refit d4feedback --resume "$dest/d4transfer" "${donor[@]}" --mode joint --rounds 1
rc=0
PATH=/nonexistent "$bin" certify --resume "$d4" --out "$dest/d4portfolio" --portfolios \
    --branch-percent 0 --work 80000000000 "${limits[@]}" > "$dest/d4portfolio.json" || rc=$?
(( rc == 0 || rc == 3 )) || die 'portfolio generation failed'
verify "$dest/d4portfolio"
refit d4native --resume "$dest/d4portfolio" --donor "$v/banks/d4/early/run" --mode transfer
refit d4continue --resume "$dest/d4portfolio" --rounds 2 --work 400000000000 --seconds 1800
refit d4late --resume "$dest/d4continue" --rounds 3 --work 400000000000 --seconds 1200
refit d4integrated --resume "$dest/d4portfolio" "${donor[@]}" --mode transfer --rounds 1 \
    --work 400000000000 --seconds 1800
refit d4combined --resume "$dest/d4integrated" --donor "$dest/d4late" --mode transfer \
    --work 400000000000 --seconds 1200
if (( $# == 4 )); then
    for id in d1 d3; do
        parent=$4/$id/retained/portfolios/run
        sha256sum -- "$parent"/{source.pb,proof.txt,discovery.bin} >> "$dest/inputs.sha256"
        refit "${id}feedback" --resume "$parent" --rounds 2
    done
    refit d3continue --resume "$dest/d3feedback" --rounds 3 --work 400000000000 --seconds 1800
    early=$4/d1/early/portfolios/run
    sha256sum -- "$early"/{source.pb,proof.txt,discovery.bin} >> "$dest/inputs.sha256"
    refit d1both --resume "$early" --donor "$4/d1/retained/portfolios/run" --mode transfer \
        --rounds 2 --work 400000000000 --seconds 1800
fi
sha256sum -c --quiet "$dest/inputs.sha256"
(cd "$dest" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
