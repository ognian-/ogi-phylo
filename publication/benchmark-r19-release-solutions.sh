#!/usr/bin/env bash
# Archive and replay the successful members of the paired release panels.
# Per-run metrics and failed launches remain in the release report.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 2 || $# == 4 )) || die 'usage: benchmark-r19-release-solutions.sh BINARY BUNDLE_ROOT [cold|repeat|diagnostic R19_ARCHIVE]'
bin=$(realpath -e -- "$1")
[[ -f $bin && -x $bin ]] || die 'need an executable'
if (( $# == 4 )); then mkdir -p -- "$2"; fi
base=$(realpath -e -- "$2")/solutions
[[ ! -L $base ]] || die 'unsafe solution root'
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
panels=(cold repeat)
create=false
if (( $# == 4 )); then
    [[ $3 =~ ^(cold|repeat|diagnostic)$ ]] || die 'bad panel name'
    panels=("$3")
    archive=$(realpath -e -- "$4")
    mkdir -p -- "$base"
    mkdir -- "$base/$3"
    create=true
else
    [[ -d $base ]] || die 'no solution bundle'
    if [[ -d $base/diagnostic ]]; then panels+=(diagnostic); fi
    [[ -z $(find "$base" ! -type d ! -type f -print -quit) ]] || die 'nonregular entry'
    find "$base" -mindepth 1 -maxdepth 1 -printf '%f\n' | sort | cmp - <(printf '%s\n' "${panels[@]}" | sort)
fi
pin=$here/benchmark-r19-release.tsv
[[ $(digest "$pin") == ad89babdf744821c517ac2d9016ea4d4601cc3ee8002a489f2a00f6088cb5270 ]] ||
    die 'unexpected R19 inputs'
replay_panel() (
    local panel=$1 tmp=$tmp/$1
    mkdir -- "$tmp"
    cd -- "$base/$panel"
    : > "$tmp/expected"
    expect checked.tsv
    ledger=$here/R19-$panel-solutions.tsv
    published=$here/R19-$panel-runs.tsv
    runs=$published
    if $create; then
        if [[ $panel == diagnostic ]]; then
            cp "$archive/diagnostic.tsv" "$tmp/selection"
        else
            runs=$archive/$panel-report/runs.tsv
            (cd -- "$archive/$panel-report" && checksums | cmp - SHA256SUMS)
            awk -F '\t' 'NR==1{if($60!="seed"||$15!="status")exit 1;next}
                   NF!=60||seen[$1]++{exit 1}
                   $15=="optimal" || $15=="bounded"{print $1 "\t" $1}' "$runs" > "$tmp/selection"
        fi
    else
        checksums | cmp - SHA256SUMS || die 'solution checksum mismatch'
        tail -n +2 checked.tsv | cut -f1,2 > "$tmp/selection"
    fi
    # During packaging check the archive and any published rows. Replay
    # with only the published rows must enforce the same successful subset.
    tables=()
    if [[ $panel != diagnostic ]]; then
        if $create; then tables+=("$runs"); fi
        if [[ -f $published ]]; then tables+=("$published"); fi
    fi
    for table in "${tables[@]}"; do
        awk -F '\t' 'NR==1 {if(NF!=60 || $60!="seed" || $15!="status")exit 1;next}
            NF!=60 || seen[$1]++ {exit 1}
            $15=="optimal" || $15=="bounded" {print $1 "\t" $1}' "$table" |
            cmp - "$tmp/selection" || die "solution membership $panel"
    done
    awk 'NF!=2 || $1 !~ /^[A-Za-z0-9][A-Za-z0-9_-]*$/ || $2 !~ /^(d[1-9]|d10|Startmat)$/ ||
         seen[$1]++ {exit 1} END{if(!NR) exit 1}' "$tmp/selection"
    tab name case tree UA lower upper gap lower_owner source_sha256 witness_sha256 proof_sha256 result_sha256 > "$tmp/table"
    while read -r name id; do
        read -r _ _ src _ _ _ _ _ obs ref < <(row "$pin" "$id")
        [[ $panel == diagnostic || $id == "$name" ]] || die 'case directory mismatch'
        if $create; then
            origin=$archive/$panel/$id/solution
            if [[ $panel == diagnostic ]]; then
                origin=$archive/$name
                if [[ -d $origin/solution ]]; then origin=$origin/solution; fi
            fi
            [[ $(realpath -e -- "$origin") == "$origin" ]] || die 'unsafe solution directory'
            mkdir "$name"
            cp --no-dereference -- "$origin"/{source.pb,witness.pb,RESULT.json} "$name/"
            for part in certificate evidence; do
                if [[ $part == evidence && ! -d $origin/$part ]]; then continue; fi
                mkdir "$name/$part"
                cp --no-dereference -- "$origin/$part"/{proof.txt,source.pb} "$name/$part/"
            done
            [[ -z $(find "$name" ! -type d ! -type f -print -quit) ]] || die 'nonregular solution'
        fi
        expect "$name"/{source.pb,witness.pb,RESULT.json,certificate/source.pb,certificate/proof.txt}
        if [[ -d $name/evidence ]]; then expect "$name"/evidence/{source.pb,proof.txt}; fi
        env -i PATH=/nonexistent LC_ALL=C "$bin" verify --solution "$name" --seconds 1200 --verify-work 120000000000 \
            --memory-mib 16384 > "$tmp/result" < /dev/null
        cmp "$name/RESULT.json" "$tmp/result"
        wit=$(digest "$name/witness.pb")
        proof=$(digest "$name/certificate/proof.txt")
        keys='verified source_sha256 observations_sha256 reference_sha256 witness_sha256 proof_sha256'
        [[ $(fields "$tmp/result" "$keys") == "$(tab true "$src" "$obs" "$ref" "$wit" "$proof")" ]] ||
            die "solution identity $panel/$name"
        metrics=$(fields "$tmp/result" 'witness_total actual_UA lower_bound upper_bound gap lower_owner')
        evidence=-
        if [[ -d $name/evidence ]]; then evidence=$(digest "$name/evidence/proof.txt"); fi
        for table in "${tables[@]}"; do
            [[ $(row "$table" "$id" | cut -f16-20,27,54-59) == "$(tab "$metrics" "$src" "$obs" "$ref" "$wit" "$proof" "$evidence")" ]] ||
                die "run mismatch $panel/$name"
        done
        tab "$name" "$id" "$metrics" "$src" "$wit" "$proof" "$(digest "$tmp/result")" | tee -a "$tmp/table"
    done < "$tmp/selection"
    if [[ -f $ledger ]]; then cmp "$tmp/table" "$ledger" || die "published solution mismatch $panel"; fi
    if $create; then cp "$tmp/table" checked.tsv; else cmp "$tmp/table" checked.tsv; fi
    check_inventory
    if $create; then checksums > SHA256SUMS; fi
)
# Each independent panel has its own output ledger and scratch directory.
# Wait for every readback before reporting success, even on a mismatch.
pids=()
for panel in "${panels[@]}"; do
    replay_panel "$panel" > "$tmp/$panel.log" &
    pids+=("$!")
done
failed=0
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
(( failed == 0 )) || die 'solution panel failed'
for panel in "${panels[@]}"; do cat "$tmp/$panel.log"; done
