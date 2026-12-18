#!/usr/bin/env bash
# Paired continuation trials. Input checkpoints are historical endowments.
# Each output is independently replayed without the discovery checkpoint.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r12-portfolios: $*" >&2; exit 1; }
(( $# == 4 || $# == 5 )) || die 'usage: benchmark-r12-portfolios.sh BINARY R11_DIR R7_DIR NEW_DIR [CPU_D1,CPU_D3]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
u=$(realpath -e -- "$2")
v=$(realpath -e -- "$3")
[[ -x $bin ]] || die 'missing Larch3'
if [[ -n ${5-} ]]; then
    [[ $5 =~ ^([0-9]+),([0-9]+)$ ]] || die 'expected two CPU numbers'
    cpu1=${BASH_REMATCH[1]} cpu3=${BASH_REMATCH[2]}
    [[ $cpu1 != "$cpu3" ]] || die 'expected distinct CPUs'
fi
mkdir -- "$4"
out=$(realpath -e -- "$4")
work=80000000000 verify=120000000000 seconds=1200 memory=4096
hash() { sha256sum < "$1" | cut -d' ' -f1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
object() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1"; }
[[ $(hash "$u/SHA256SUMS") == 0fdb9511e5fa330bedb3ec03608a8ab58a92e39af4d3aad549053f6f7cb3f57a &&
   $(hash "$v/SHA256SUMS") == a808eb50288721406aaf55f46e577decc4f58e8c689d5fb6ab1ae887cc636789 ]] ||
   die 'unexpected R11 or R7 manifest'
sha256sum -- "$bin" "$u/SHA256SUMS" "$v/SHA256SUMS" \
    "$here"/{benchmark-r12-portfolios.sh,bench-json.awk,benchmark-banks.object.awk} > "$out/inputs.sha256"
for id in d1 d3; do
    for source in retained early; do
        if [[ $source == retained ]]; then root=$u; rel=completion/$id/rows/run
        else root=$v; rel=banks/$id/early/run; fi
        d="$out/$id/$source/seed"
        mkdir -p -- "$d"
        for file in proof.txt source.pb discovery.bin RESULT.json; do
            want=$(awk -v path="./$rel/$file" '$2==path{print $1}' "$root/SHA256SUMS")
            cp -- "$root/$rel/$file" "$d/$file"
            [[ $(hash "$d/$file") == "$want" ]] || die "input changed $root/$rel/$file"
            sha256sum -- "$root/$rel/$file" "$d/$file" >> "$out/inputs.sha256"
        done
    done
done
identity='verified proof_version lower_bound upper_bound actual_ua source_sha256 proof_sha256 observations_sha256 reference_sha256'
cost='work verify_work elapsed_ns peak_bytes'
search='status restored checkpointed passes solves pivots state_rows branch_percent branch_work interrupted_round'
stats='rounds refits incidence_work shape_work parents ingredients groups wide_groups productive_groups extensions glues doubles circuits incidence_offered incidence_added wide_added contrasts fractional_scans challenger_scans shape_offered shape_added triples weighted four near wide_paid shape_paid late_paid limited'
tab case source policy cpu prior lower upper proof replay_work $cost $search > "$out/head.tsv"
tab case source $stats > "$out/portfolio-head.tsv"
invoke() {
    local phase=$1 code=0
    shift
    printf '%q ' PATH=/nonexistent "$bin" "$@" > "$phase.cmd"
    printf '\n' >> "$phase.cmd"
    TIMEFORMAT=$'%R\t%U\t%S'
    { time PATH=/nonexistent "$bin" "$@" > "$phase.json" 2> "$phase.stderr" || code=$?; } 2> "$phase.time"
    [[ $code == 0 || ( $phase == producer && $code == 3 ) ]] || die "$PWD/$phase failed with $code"
}
trial() (
    local id=$1 cpu=$2 source=$3 arm=$4 flags=() dir="$out/$1/$3" seed="$out/$1/$3/seed"
    mkdir -- "$dir/$arm"
    cd "$dir/$arm"
    [[ $arm != portfolios ]] || flags+=(--portfolios)
    local low high raw proof obs ref
    read -r low high raw proof obs ref < <(fields "$seed/RESULT.json" 'lower_bound upper_bound source_sha256 proof_sha256 observations_sha256 reference_sha256')
    echo "$id $source $arm on CPU $cpu from $low" >&2
    invoke producer certify --resume "$seed" "${flags[@]}" --branch-percent 0 --out "$PWD/run" \
        --work "$work" --verify-work "$verify" --seconds "$seconds" --memory-mib "$memory"
    cmp producer.json run/RESULT.json
    mkdir replay
    cp -- run/{proof.txt,source.pb} replay/
    invoke checked verify --certificate "$PWD/replay" --verify-work "$verify" --seconds "$seconds" --memory-mib "$memory"
    [[ $(fields checked.json "$identity") == "$(fields producer.json "$identity")" ]] || die "$PWD replay mismatch"
    local ok version lb ub ua input checked observed reference total charged replay spent overhead
    read -r ok version lb ub ua input checked observed reference < <(fields checked.json "$identity")
    [[ $ok == true && $ua == 0 && $input == "$raw" && $observed == "$obs" && $reference == "$ref" &&
       $ub == "$high" && $lb -ge $low && $(hash run/proof.txt) == "$checked" &&
       $(hash run/source.pb) == "$raw" && $(fields producer.json prior_proof_sha256) == "$proof" ]] ||
       die "$PWD invalid lineage"
    read -r total charged spent overhead < <(fields producer.json 'work verify_work improvement_work certify_work')
    replay=$(fields checked.json verify_work)
    ((total <= work && charged <= verify && replay <= verify && total == spent + overhead)) || die "$PWD cost mismatch"
    object producer.json discovery > discovery.json
    [[ $(fields discovery.json 'restored branch_percent branch_work') == "$(tab true 0 0)" ]] ||
       die "$PWD unexpected restart"
    if [[ $arm == portfolios ]]; then
        object discovery.json portfolios > portfolios.json
        tab "$id" "$source" "$(fields portfolios.json "$stats")" > portfolio.tsv
    fi
    tab "$id" "$source" "$arm" "$cpu" "$low" "$lb" "$ub" "$checked" "$replay" \
        "$(fields producer.json "$cost")" "$(fields discovery.json "$search")" > result.tsv
    sha256sum -- "$PWD"/{*.json,*.cmd,*.tsv,*.time,run/*,replay/*} > trial.sha256
    echo "$id $source $arm checked [$lb,$ub], work $total" >&2
)
worker() {
    local id=$1 cpu=$2
    if [[ $cpu != - ]]; then taskset -cp "$cpu" "$BASHPID" >/dev/null; fi
    for source in retained early; do
        for arm in portfolios control; do trial "$id" "$cpu" "$source" "$arm"; done
    done
}
if [[ -n ${5-} ]]; then
    worker d1 "$cpu1" & first=$!
    worker d3 "$cpu3" & second=$!
    failed=0
    wait "$first" || failed=1
    wait "$second" || failed=1
    (( !failed )) || die 'incomplete paired campaign'
else
    worker d1 -
    worker d3 -
fi
cat "$out"/{head.tsv,d{1,3}/{retained,early}/{portfolios,control}/result.tsv} > "$out/results.tsv"
cat "$out"/{portfolio-head.tsv,d{1,3}/{retained,early}/portfolios/portfolio.tsv} > "$out/portfolios.tsv"
sha256sum -- "$out"/{inputs.sha256,results.tsv,portfolios.tsv,d{1,3}/{retained,early}/{portfolios,control}/trial.sha256} > "$out/pins.sha256"
sha256sum --quiet -c "$out"/{inputs.sha256,pins.sha256,d{1,3}/{retained,early}/{portfolios,control}/trial.sha256}
cut -f1-7 "$out/results.tsv"
