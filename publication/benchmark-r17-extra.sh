#!/usr/bin/env bash
# Independent replay of selected R17 controlled trials. The bundle carries
# the source and proof for each endpoint, including repeated endpoints.
# Discovery states, prices, histories and producer reports stay outside it.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 2 || $# == 3 )) || die 'usage: benchmark-r17-extra.sh BINARY BUNDLE_ROOT [R17_ARCHIVE]'
bin=$(realpath -e -- "$1")
bundle=$(realpath -e -- "$2")
[[ -x $bin ]] || die 'missing verifier'

# Snapshot the completed prefix only. The d7 driver appends a stage
# after verifying the proof, identity and parent link. Ignore work in flight.
create=false
if (( $# == 3 )); then
    new=$(realpath -e -- "$3")
    late=$(awk -F '\t' 'NF!=11 || $1!=NR-1 {exit 1} END{print NR}' "$new/integer/d7-next/stages.tsv")
    create=true
else
    [[ -d $bundle/extra && ! -L $bundle/extra ]] || die 'missing extra directory'
    [[ -z $(find "$bundle/extra" ! -type d ! -type f -print -quit) ]] || die 'nonregular extra file'
    late=$(awk -F '\t' '$2~/^d7-late-/ {n++} END{print n+0}' "$bundle/extra/extra.tsv")
fi
(( late >= 3 )) || die 'missing verified d7 late stages'

experiments=(d1-{control,release} d{3,4}-rescan d{6,7}-{long,restart-0,restart-1,restart-2})
for ((i=0;i<late;++i)); do experiments+=("d7-late-$i"); done
experiments+=(d10-{plain,history,slack,paid,periodic,split,carry,reset} d10-cold-{harvest,operands,growth,growth2})
experiments+=(d{1,3,4}-switch d10-stage7)
for id in d3 d4; do
    status=$(row "$here/R17-depth-tail.tsv" "$id" | cut -f4)
    if [[ $status == checked ]]; then experiments+=("$id-tail"); else [[ $status == limited ]]; fi
done
for arm in extend fork-ordinary fork-participation next-ordinary next-participation; do
    ledger=$here/R17-$arm.tsv
    awk -F '\t' 'NR>1 && ($1!="d10" || $3!=NR-1 || NF!=14){exit 1}
                 END{if(NR<2 || NR>4)exit 1}' "$ledger" || die 'invalid extension ledger'
    records=$(wc -l < "$ledger")
    for ((i=1;i<records;++i)); do experiments+=("d10-$arm-$i"); done
done
depth=$here/R17-depth-more.tsv
awk -F '\t' 'NR>1 && ($1!="d4" || NF!=10 || $4!~/^(checked|limited)$/){exit 1}
             END{if(NR<2 || NR>5)exit 1}' "$depth" || die 'invalid depth ledger'
while read -r i;do experiments+=("d4-cont-$i");done < <(awk -F '\t' '$4=="checked"{print NR-2}' "$depth")
experiments+=(Startmat-direct)
origin() {
    local name=$1 id=${1%%-*}
    case "$name" in
        d[134]-switch) src=$new/switch-$id/run;;
        d[34]-tail) src=$new/depth-tail-$id/run;;
        d10-extend-*) src=$new/extend-d10/${name##*-}/run;;
        d10-fork-*|d10-next-*) src=$new/${name#d10-};src=${src%-*}/${name##*-}/run;;
        d4-cont-0) src=$new/depth-more-d4/run;;
        d4-cont-*) src=$new/depth-next-${name##*-}/run;;
        d10-stage7) src=$new/cold/d10/solution/step-7;;
        Startmat-direct) src=$new/direct-check;;
        d1-*) src=$new/complement/$name/run;;
        d[34]-rescan) src=$new/depth/$id/run;;
        d[67]-long) src=$new/integer/$name/0/run;;
        d[67]-restart-*) src=$new/integer/$id-restart/${name##*-}/run;;
        d7-late-*) src=$new/integer/d7-next/${name##*-}/run;;
        d10-cold-*) src=$new/projections/cold/${name#d10-cold-}/run;;
        d10-*) src=$new/projections/main/${name#d10-}/run;;
        *) die "unknown trial $name";;
    esac
    for file in "$src"/{RESULT.json,source.pb,proof.txt}; do
        [[ -s $file && -f $file && ! -L $file ]] || die "missing or nonregular input $file"
    done
}
if $create; then
    for name in "${experiments[@]}"; do origin "$name"; done
    mkdir -- "$bundle/extra"
fi
cd -- "$bundle/extra"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if ! $create; then checksums | cmp - SHA256SUMS || die 'extra checksum mismatch'; fi
expect extra.tsv
tab case experiment lower upper proof_sha256 verify_work > "$tmp/table"
for name in "${experiments[@]}"; do
    id=${name%%-*}
    read -r _ _ founder _ _ tree _ _ obs ref < <(row "$here/benchmark-r17-release.tsv" "$id")
    if [[ $name == Startmat-direct ]]; then
        # This control continues the literal from the first cold launch.
        tree=$(row "$here/R17-cold-runs.tsv" Startmat | cut -f16)
    fi
    if $create; then
        origin "$name"
        mkdir -- "$name"
        cp --no-dereference -- "$src"/{source.pb,proof.txt} "$name/"
        if [[ $name == Startmat-direct ]]; then cp --no-dereference -- "$src/witness.pb" "$name/"; fi
        [[ -z $(find "$name" ! -type d ! -type f -print -quit) ]] || die 'nonregular input'
    fi
    expect "$name"/{proof.txt,source.pb}
    if [[ $name == Startmat-direct ]]; then
        expect "$name/witness.pb"
        [[ $(digest "$name/source.pb") == "$founder" ]] || die 'wrong original founder'
    fi
    PATH=/nonexistent "$bin" verify --certificate "$name" --verify-work 120000000000 \
        --seconds 1200 --memory-mib 4096 > "$tmp/report"
    sha=$(digest "$name/proof.txt")
    common='verified upper_bound observations_sha256 reference_sha256 proof_sha256 source_sha256'
    [[ $(fields "$tmp/report" "status lower_available upper_available $common") == \
       "$(tab verified true true true "$tree" "$obs" "$ref" "$sha" "$(digest "$name/source.pb")")" ]] ||
        die "$name proof identity"
    lower=$(fields "$tmp/report" lower_bound)
    if [[ $name == Startmat-direct ]]; then
        [[ $(fields "$tmp/report" witness_sha256) == "$(digest "$name/witness.pb")" ]] || die 'wrong witness'
    elif [[ $name == d10-extend-* || $name == d10-fork-* || $name == d10-next-* ]]; then
        arm=${name#d10-}
        line=$(awk -F '\t' -v k="${name##*-}" '$3==k {print $5 FS $14}' "$here/R17-${arm%-*}.tsv")
        [[ $line == "$(tab "$lower" "$sha")" ]] || die 'extension mismatch'
    elif [[ $name == d4-cont-* ]]; then
        line=$(awk -F '\t' -v k="${name##*-}" 'NR==k+2 {print $5 FS $10}' "$depth")
        [[ $line == "$(tab "$lower" "$sha")" ]] || die 'depth mismatch'
    elif [[ $name == *-tail ]]; then
        [[ $(row "$here/R17-depth-tail.tsv" "$id" | cut -f5,10) == "$(tab "$lower" "$sha")" ]] || die 'refit mismatch'
    elif [[ $name == *-switch ]]; then
        [[ $(row "$here/R17-switch.tsv" "$id" | cut -f6,20) == "$(tab "$lower" "$sha")" ]] || die 'switch mismatch'
    fi
    [[ $lower =~ ^(0|[1-9][0-9]{0,5})$ && $lower -le $tree ]] || die "$name interval"
    if $create; then
        report=$src/RESULT.json
        [[ $(fields "$report" 'verified lower_available upper_available lower_bound upper_bound') == \
           "$(tab true true true "$lower" "$tree")" ]] || die "$name producer mismatch"
        if [[ $name == *-rescan ]]; then
            # Refit reports omit receipt digests. Cross-check their separate
            # replay ledger when present, as well as the actual scan flag.
            [[ $(fields "$report" rescan) == true ]] || die "$name missing rescan"
            if [[ -f $here/R17-depth.tsv ]]; then
                [[ $(row "$here/R17-depth.tsv" "$id" | cut -f30) == "$sha" ]] || die "$name depth pin"
            fi
        elif [[ $name != *-tail && $name != d4-cont-* ]]; then
            [[ $(fields "$report" "$common") == "$(fields "$tmp/report" "$common")" ]] ||
                die "$name producer identity"
        fi
        if [[ $name == d7-late-* ]]; then
            [[ $(fields "$src/../checked.json" "$common lower_bound") == "$(fields "$tmp/report" "$common lower_bound")" ]] ||
                die "$name late stage mismatch"
        fi
    fi
    tab "$id" "$name" "$lower" "$tree" "$sha" "$(fields "$tmp/report" verify_work)" | tee -a "$tmp/table"
done
if $create; then cp "$tmp/table" extra.tsv; else cmp "$tmp/table" extra.tsv; fi
if [[ -f $here/R17-extra.tsv ]]; then cmp extra.tsv "$here/R17-extra.tsv"; fi
check_inventory
if $create; then checksums > SHA256SUMS; fi
