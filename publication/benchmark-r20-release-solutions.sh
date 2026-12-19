#!/usr/bin/env bash
# Keep the collected rows, including failures. Only independently verified
# successes enter the compact solution bundle for each mode and panel.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
die() { echo "benchmark-r20: $*" >&2; exit 1; }
pin=$here/benchmark-r20-release.tsv
[[ $(digest "$pin") == f58f2ea9a2d82e8a05628c0d5a7ae7663539e2f8ad3fa0fe31f81ff3dbfe4540 ]] ||
    die 'unexpected R20 targets'
modes=(public comparison)
panels=(cold repeat)
start_check() {
    bin=$(realpath -e -- "$1")
    [[ -x $bin && -f $bin ]] || die 'expected an installed verifier'
    tmp=$(mktemp -d)
    trap 'rm -rf -- "$tmp"' EXIT
}
fresh_verify() {
    env -i PATH=/nonexistent LC_ALL=C "$bin" verify "$1" "$2" \
        --seconds 1200 --memory-mib 8192 --verify-work 120000000000 < /dev/null
}
regular() {
    [[ -d $1 && ! -L $1 && -z $(find "$1" ! -type d ! -type f -print -quit) ]] ||
        die "missing or nonregular bundle $1"
}
copy_regular() {
    local src=$1 dest=$2
    [[ -f $src && $(realpath -e -- "$src") == "$src" ]] || die "unsafe or missing $src"
    mkdir -p -- "$(dirname -- "$dest")"
    cp -- "$src" "$dest"
}
published() {
    local record=$here/R20-$1
    if [[ -f $record ]]; then cmp "$record" "$2" || die "published $record differs"; fi
}
# The two archives share an immutable set of attempt rows. Keep this check
# usable without the original run directories or an installed solver.
check_panel() {
    local name dir=$1 mode=$2 panel=$3
    for name in runs launches; do published "$mode-$panel-$name.tsv" "$dir/$name.tsv"; done
    (cd -- "$tmp" && awk -v mode="$mode" -f "$here/benchmark-r20-release.awk" "$pin" \
        "$here/R20-budgets.tsv" "$here/R20-public.tsv" "$dir/launches.tsv" "$dir/runs.tsv") ||
        die "invalid $mode/$panel report"
    # The release scorer also accepts partial panels for diagnostics. Here
    # every case must be accounted for, even when no solution survived.
    awk -F '\t' -v p="$panel" '
        FNR==1 {next}
        ARGIND==1 {if($4!=p || seen[$1]++)exit 1; next}
        $2!~/^[0-9a-f-]{36}$/ || $3!~/^[0-9a-f]{64}$/ {exit 1}
        $15=="bounded"||$15=="optimal" {
            for(i=16;i<=20;i++)if($i!~/^(0|[1-9][0-9]{0,11})$/)exit 1
            if($27!~/^(certificate|evidence)$/ || $28!~/^(witness\.pb|certificate|evidence)$/ ||
               $57!~/^[0-9a-f]{64}$/ || $58!~/^[0-9a-f]{64}$/ || ($59!="-"&&$59!~/^[0-9a-f]{64}$/) ||
               ($28=="witness.pb" && $19!=$16) || ($59=="-" && ($27=="evidence"||$28=="evidence")))exit 1
            next
        }
        $15!~/^(SOLVE_FAILED|REPLAY_FAILED|INVALID_RESULT|INVALID_COST)$/ {exit 1}
        END{if(length(seen)!=10)exit 1}
    ' "$dir/launches.tsv" "$dir/runs.tsv" || die "bad $mode/$panel attempt set"
}
stage_panel() {
    local name dir=$1 mode=$2 panel=$3 report=$archive/$2/$3-report
    regular "$report"
    (cd -- "$report" && checksums | cmp - SHA256SUMS) || die "report checksum $mode/$panel"
    cut -f3 "$report/runs.tsv" | tail -n +2 | sort -u | cmp - <(digest "$bin") || die 'launcher differs from verifier'
    for name in runs launches; do copy_regular "$report/$name.tsv" "$dir/$name.tsv"; done
}
check_trials() {
    local dir=$1 mode name
    awk -F '\t' 'FNR>1 && (seen[$2]++ || (binary && binary!=$3)) {exit 1}
         FNR>1 {binary=$3}
         END {if(length(seen)!=40)exit 1}' "$dir"/{public,comparison}/{cold,repeat}/runs.tsv ||
        die 'expected forty distinct trials on one executable'
    for mode in "${modes[@]}"; do
        for name in launches runs; do
            awk 'NR==1 || FNR>1' "$dir/$mode"/{cold,repeat}/"$name.tsv" > "$tmp/$name.tsv"
        done
        (cd -- "$tmp" && awk -v mode="$mode" -f "$here/benchmark-r20-release.awk" "$pin" \
            "$here/R20-budgets.tsv" "$here/R20-public.tsv" launches.tsv runs.tsv) || die "bad $mode pair"
        for name in gates summary; do published "$mode-$name.tsv" "$tmp/$name.tsv"; done
        awk -F '\t' -v m="$mode" 'NR==2{print m, $1, $4 "/20 verified,", $21 "/10 pairs"}' "$tmp/summary.tsv" >&2
    done
}
solution_files() {
    printf '%s\n' source.pb witness.pb RESULT.json certificate/{source.pb,proof.txt}
    if [[ $1 != - ]]; then printf '%s\n' evidence/{source.pb,proof.txt}; fi
}
check_solution() {
    local dir=$1 record=$2 evidence=$3 keys actual expected
    fresh_verify --solution "$dir" > "$tmp/replayed.json"
    cmp "$dir/RESULT.json" "$tmp/replayed.json" || die "changed result $dir"
    cmp "$dir/witness.pb" "$dir/certificate/source.pb" || die "certificate source $dir"
    keys='status witness_total actual_UA lower_bound upper_bound gap lower_owner upper_owner'
    keys+=' source_sha256 observations_sha256 reference_sha256 witness_sha256 proof_sha256'
    actual=$(fields "$tmp/replayed.json" "$keys")
    [[ $actual == "$(cut -f15-20,27,28,54-58 <<< "$record")" ]] || die "launch mismatch $dir"
    keys='controller verified witness source_sha256 witness_sha256 proof_sha256'
    expected=$(tab solve true witness.pb "$(digest "$dir/source.pb")" "$(digest "$dir/witness.pb")" \
        "$(digest "$dir/certificate/proof.txt")")
    if [[ $evidence != - ]]; then
        [[ $(digest "$dir/evidence/proof.txt") == "$evidence" ]] || die "evidence hash $dir"
        keys+=' evidence_proof_sha256 evidence_source_sha256'
        expected+=$(tab '' "$evidence" "$(digest "$dir/evidence/source.pb")")
    fi
    [[ $(fields "$tmp/replayed.json" "$keys") == "$expected" ]] || die "unverified solution $dir"
}

if [[ ${BASH_SOURCE[0]} != "$0" ]]; then return 0; fi
(( $# == 2 || $# == 5 )) ||
    die 'usage: benchmark-r20-release-solutions.sh BINARY BUNDLE_ROOT [public|comparison cold|repeat R20_ARCHIVE]'
start_check "$1"
create=false
if (( $# == 5 )); then
    [[ $3 =~ ^(public|comparison)$ && $4 =~ ^(cold|repeat)$ ]] || die 'bad mode or panel'
    modes=("$3")
    panels=("$4")
    archive=$(realpath -e -- "$5")
    mkdir -p -- "$2"
    create=true
fi
root=$(realpath -e -- "$2")/solutions
if $create; then
    [[ ! -L $root && ! -L $root/$3 ]] || die 'unsafe solution root'
    mkdir -p -- "$root/$3"
    mkdir -- "$root/$3/$4"
else
    regular "$root"
    shopt -s dotglob
    (cd -- "$root" && printf '%s\n' * | cmp - <(printf '%s\n' comparison public))
    for mode in "${modes[@]}"; do
        (cd -- "$root/$mode" && printf '%s\n' * | cmp - <(printf '%s\n' cold repeat))
    done
    check_trials "$root"
fi
for mode in "${modes[@]}"; do
    for panel in "${panels[@]}"; do
        dir=$root/$mode/$panel
        cd -- "$dir"
        if $create; then stage_panel "$dir" "$mode" "$panel"
        else checksums | cmp - SHA256SUMS || die "checksum mismatch $dir"; fi
        check_panel "$dir" "$mode" "$panel"
        : > "$tmp/expected"
        expect runs.tsv launches.tsv checked.tsv
        tab case trial status tree UA lower upper gap lower_owner upper_owner source_sha256 \
            witness_sha256 proof_sha256 evidence_sha256 result_sha256 > "$tmp/table"
        for id in d{1..10}; do
            record=$(row runs.tsv "$id")
            status=$(cut -f15 <<< "$record")
            [[ $status == bounded || $status == optimal ]] || continue
            evidence=$(cut -f59 <<< "$record")
            while read -r part; do
                expect "$id/$part"
                if $create; then copy_regular "$archive/$mode/$panel/$id/solution/$part" "$id/$part"; fi
            done < <(solution_files "$evidence")
            check_solution "$id" "$record" "$evidence"
            tab "$(cut -f1,2,15-20,27,28,54,57-59 <<< "$record")" "$(digest "$tmp/replayed.json")" >> "$tmp/table"
            tab "$mode" "$panel" "$id" "$status" "$(cut -f16-20 <<< "$record")"
        done
        published "$mode-$panel-solutions.tsv" "$tmp/table"
        if $create; then cp "$tmp/table" checked.tsv; else cmp "$tmp/table" checked.tsv; fi
        check_inventory
        if $create; then checksums > SHA256SUMS; fi
    done
done
