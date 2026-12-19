#!/usr/bin/env bash
# Replay the ten frozen R20 references alone, or build and replay the
# d-series register with any stronger records from the two paired panels.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r20-release-solutions.sh"
baseline=$here/R20-baseline.tsv
[[ $(digest "$baseline") == 63e4d5bca7ae5bbc5662ff049a2d87fc4ff3f10a5628bb8642e7a44160187fab &&
   $(digest "$here/R19-replay.tsv") == f9ba58d1e4aa1de5b547ccd94e025341e22a8c3294281cf788d0d17280b02b2b ]] ||
    die 'unexpected reference or native pins'

# Keep R19 on ties. Order equal gains by public before fixed budgets,
# then cold before repeat. No row may borrow another launch's literal.
select_receipts() {
    local id mode panel target prior native owner lower tree status value literal part
    tab case origin lower tree
    for id in d{1..10}; do
        read -r _ _ _ _ _ target prior native _ < <(row "$pin" "$id")
        owner=retained lower=$native tree=$target
        for mode in "${modes[@]}"; do
            for panel in "${panels[@]}"; do
                read -r status literal value part < <(row "attempts/$mode/$panel/runs.tsv" "$id" | cut -f15,16,18,27)
                [[ $status == bounded || $status == optimal ]] || continue
                if (( literal <= target && (value > lower || (value == lower && literal < tree)) )); then
                    owner=$mode/$panel/$id/solution/$part lower=$value tree=$literal
                fi
            done
        done
        tab "$id" "$owner" "$lower" "$tree"
    done
}

# Replay a stand-alone proof in a process with no producer state. The proof
# may be issued on a tree different from the founder. Check its own hash
# and UA as well as the founder's named observations and reference.
verify_receipt() {
    local track=$1 owner=$2 lower=$3 upper=$4 version=$5 proof=$6 source=$7 ua=$8
    local dir=$id/$1 keys summary report v hi gap score literal optimum work
    expect "$dir"/{source.pb,proof.txt,checked.json}
    if $create; then
        local src=$archive/$owner
        if [[ $owner == retained ]]; then src=$tmp/receipts/$id/${track%_reference}; fi
        for part in source.pb proof.txt; do copy_regular "$src/$part" "$dir/$part"; done
    fi
    literal=$(digest "$dir/source.pb")
    [[ $source == - || $source == "$literal" ]] || die "unexpected literal $dir"
    [[ $proof == "$(digest "$dir/proof.txt")" ]] || die "unexpected proof $dir"
    fresh_verify --certificate "$dir" > "$tmp/check.json"
    keys='status verified lower_available upper_available ua_available lower_bound observations_sha256 reference_sha256'
    keys+=' source_sha256 proof_sha256'
    summary=$(fields "$tmp/check.json" "$keys")
    [[ $summary == "$(tab verified true true true true "$lower" "$obs" "$ref" "$literal" "$proof")" ]] ||
        die "invalid proof $dir"
    report=$(fields "$tmp/check.json" 'proof_version upper_bound gap actual_ua globally_optimal')
    read -r v hi gap score optimum <<< "$report"
    [[ $v =~ ^[0-9]+$ && $hi =~ ^[0-9]+$ && $score =~ ^[0-9]+$ &&
       $hi -ge $lower && $score -le $hi && $gap == "$((hi-lower))" &&
       ( $upper == - || $hi == "$upper" ) && ( $ua == - || $score == "$ua" ) &&
       ( $version == - || $v == "$version" ) &&
       ( ( $gap == 0 && $optimum == true ) || ( $gap != 0 && $optimum == false ) ) ]] ||
        die "proof interval or UA $dir"
    if $create; then
        cp -- "$tmp/check.json" "$dir/checked.json"
    else
        keys+=' proof_version upper_bound gap actual_ua globally_optimal'
        [[ $(fields "$dir/checked.json" "$keys") == "$(tab "$summary" "$report")" ]] ||
            die "fresh verification differs for $dir"
    fi
    work=$(fields "$dir/checked.json" verify_work)
    [[ $work =~ ^[0-9]+$ ]] || die "invalid work $dir"
    tab "$id" "$track" "$v" "$lower" "$hi" "$gap" "$proof" "$work" "$owner" "$literal" "$score" |
        tee -a "$tmp/replay.tsv"
}

verify_native() {
    local version lower tree gap sha record mode panel path owner source ua evidence file
    if [[ $origin == retained ]]; then
        read -r _ _ version lower tree gap sha _ < <(row "$here/R19-replay.tsv" "$id" native)
        [[ $lower == "$native" && $tree == "$target" && $gap == "$((target-native))" ]] ||
            die "native pin differs $id"
        verify_receipt native retained "$lower" "$tree" "$version" "$sha" - 0
        return
    fi
    IFS=/ read -r mode panel _ _ owner <<< "$origin"
    record=$(row "attempts/$mode/$panel/runs.tsv" "$id")
    read -r ua source sha evidence < <(cut -f17,57-59 <<< "$record")
    tree=$ntree
    # When the lower proof and literal are attached to different owners,
    # keep and verify the whole solution too. Never credit the upper of
    # an evidence proof as the score of the saved witness.
    if [[ $owner == evidence || $(cut -f19 <<< "$record") != "$tree" ]]; then
        path=$id/solution
        while read -r file; do
            expect "$path/$file"
            if $create; then copy_regular "$archive/$mode/$panel/$id/solution/$file" "$path/$file"; fi
        done < <(solution_files "$evidence")
        check_solution "$path" "$record" "$evidence"
        if [[ $owner == evidence ]]; then sha=$evidence; fi
        source=$(digest "$path/$owner/source.pb")
        tree=- ua=-
    fi
    verify_receipt native "$origin" "$nlb" "$tree" - "$sha" "$source" "$ua"
}

if [[ ${BASH_SOURCE[0]} != "$0" ]]; then return 0; fi
reference=false
if [[ ${1:-} == references ]]; then reference=true; shift; fi
if $reference; then
    (( $# == 2 || $# == 3 )) || die 'usage: benchmark-r20-receipts.sh references BINARY BUNDLE_ROOT [R19_ARCHIVE]'
    name=references
else
    (( $# == 2 || $# == 4 )) || die 'usage: benchmark-r20-receipts.sh BINARY BUNDLE_ROOT [R19_ARCHIVE R20_ARCHIVE]'
    name=receipts
fi
start_check "$1"
create=false
archive=-
if (( $# > 2 )); then
    create=true
    mkdir -p -- "$2"
    old=$(realpath -e -- "$3")/larch3-r19-proofs.tar.gz
    [[ $(digest "$old") == fa77ced533880d0619f556619c07cfa8221c2bd567b9fd02c5e73dd5fa47c991 ]] ||
        die 'unexpected R19 proof archive'
    tar -C "$tmp" -xzf "$old" receipts
    if ! $reference; then archive=$(realpath -e -- "$4"); fi
fi
out=$(realpath -e -- "$2")/$name
if $create; then mkdir -- "$out"; else regular "$out"; fi
cd -- "$out"
if ! $create; then checksums | cmp - SHA256SUMS || die 'proof bundle checksum mismatch'; fi
expect replay.tsv
tab case track version lower upper gap proof_sha256 replay_work origin source_sha256 UA > "$tmp/replay.tsv"
tables=(replay)
if ! $reference; then
    for mode in "${modes[@]}"; do
        for panel in "${panels[@]}"; do
            dir=$out/attempts/$mode/$panel
            expect "attempts/$mode/$panel"/{runs,launches}.tsv
            if $create; then stage_panel "$dir" "$mode" "$panel"; fi
            check_panel "$dir" "$mode" "$panel"
        done
    done
    check_trials "$out/attempts"
    expect selection.tsv register.tsv
    select_receipts > "$tmp/selection.tsv"
    tables+=(selection register)
    tab case tree R19_native prior_best R20_native native_gain best_verified native_shortfall certified_gap \
        native_proof native_sha256 native_tree tree_shortfall > "$tmp/register.tsv"
fi

for id in d{1..10}; do
    read -r _ _ _ _ _ target prior native obs ref < <(row "$pin" "$id")
    read -r _ lower tree track version _ _ _ _ _ _ _ proof < <(row "$baseline" "$id")
    [[ $tree == "$target" && $lower == "$prior" ]] || die "reference target differs $id"
    if $reference; then
        verify_receipt "$track" retained "$lower" "$tree" "$version" "$proof" - 0
        continue
    fi
    read -r _ origin nlb ntree < <(row "$tmp/selection.tsv" "$id")
    verify_native
    nsha=$(digest "$id/native/proof.txt")
    if [[ $track != native || $origin != retained ]]; then
        if [[ $track == native ]]; then track=native_reference; fi
        verify_receipt "$track" retained "$lower" "$tree" "$version" "$proof" - 0
    else
        [[ $nsha == "$proof" && $nlb == "$prior" ]] || die "reference proof differs $id"
    fi
    best=$((nlb>prior ? nlb : prior))
    (( nlb >= native && best <= ntree && ntree <= target )) || die "inconsistent records $id"
    tab "$id" "$ntree" "$native" "$prior" "$nlb" "$((nlb-native))" "$best" "$((best-nlb))" \
        "$((ntree-best))" "$origin" "$nsha" "$ntree" 0 >> "$tmp/register.tsv"
done
for table in "${tables[@]}"; do
    if $create; then cp "$tmp/$table.tsv" .; else cmp "$table.tsv" "$tmp/$table.tsv"; fi
done
if ! $reference && [[ -f $here/R20.tsv || -f $here/R20-replay.tsv ]]; then
    cmp register.tsv "$here/R20.tsv"
    cmp replay.tsv "$here/R20-replay.tsv"
fi
check_inventory
if $create; then checksums > SHA256SUMS; fi
