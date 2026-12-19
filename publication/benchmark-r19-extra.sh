#!/usr/bin/env bash
# Archive the warm comparisons separately from both cold panels. Refit
# RESULT.json omits file hashes, so recompute them from the staged proof.
# "audit ARCHIVE" enumerates attempts and copied stages without a replay.
# "list ARCHIVE" gives one row per completed producer for packaging.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
pin=$here/benchmark-r19-release.tsv
[[ $(digest "$pin") == ad89babdf744821c517ac2d9016ea4d4601cc3ee8002a489f2a00f6088cb5270 ]] ||
    die 'unexpected R19 inputs'

# The path determines provenance. In particular, transferring an archived
# donor is assisted even when it contains only its paid rows. Both arms of
# the native d4 forks descend from the same R18 stage 3 checkpoint.
control() {
    local path=$1 name=${1%/run} id=${1%%/*} track=native
    shift
    [[ $path =~ ^([A-Za-z0-9][A-Za-z0-9_.+-]*/)+run$ ]] || die 'invalid control path'
    case $path in
        d1/prepared-*/run|d1/*-old-*/run) track=assisted ;;
        lineage/rows/run|lineage/menu/run|lineage/release/run|lineage/depth/run) id=d1 ;;
        d1/classic*/run|d1/challenger*/run|d4/transfer/control/run|d4/assisted/control/run|d4/forks/*/run) ;;
        d4/assisted/*/run|d4/transfer/*/run|d4/only-*/shapes-*/run|d4/recover-*/seed-*/run) track=assisted ;;
        d10/structure604/*/run) track=assisted ;;
        d10/fixture/*|d10/branch-test/*) die 'fixture is not a benchmark receipt' ;;
        d10/*/[ab]/run) ;;
        comparison/certify-[cd][cd]*/run|graft/certify-dc/run|graft/certify-old/run) id=Startmat; track=assisted ;;
        *) die "unknown R19 control $path" ;;
    esac
    tab "$id" "${name//\//-}" "$path" "$track" "$@"
}

# Each driver records the producer exit and independent check separately.
# A later failure in a wrapper or another branch cannot disqualify an
# already replayed stage. An attempt without a proof gets no nomination.
control_files() {
    case $1 in
        d1/*) command_file=producer.cmd; exit_file=producer.exit; report_file=checked.json ;;
        lineage/*) command_file=command; exit_file=exit; report_file=replay.json ;;
        d4/*) command_file=produce.cmd; exit_file=produce.code; report_file=verified.json ;;
        d10/*) command_file=command; exit_file=status; report_file=replayed.json ;;
        comparison/*) command_file=issue.cmd; exit_file=issue.code; report_file=verify.json ;;
        graft/*)
            local trial=${1%/run}
            command_file=../issue-${trial##*-}.cmd
            exit_file=../issue-${trial##*-}.rc
            report_file=verify.json ;;
    esac
}
controls() (
    local mode=${2:-list} dir path command_file exit_file report_file rc state wrapper shared cmd file
    cd -- "$1"
    shopt -s nullglob
    if [[ $mode == audit ]]; then
        tab case experiment origin track status producer_exit wrapper_exit shared_from
    fi
    for dir in d1/* lineage/{rows,menu,release,depth} d4/{assisted,transfer}/* d4/only-*/shapes-* \
               d4/recover-*/seed-* d4/forks/*/* d10/*/[ab] comparison/certify-[cd][cd]* graft/certify-{dc,old}; do
        [[ -d $dir && $dir != d10/fixture/* && $dir != d10/branch-test/* ]] || continue
        path=$dir/run
        control_files "$dir"
        [[ -e $dir/$command_file || -e $dir/$exit_file || -d $path ]] || continue
        rc=-
        if [[ -s $dir/$exit_file ]]; then rc=$(<"$dir/$exit_file"); fi
        if [[ -s $path/RESULT.json && -s $path/proof.txt && -s $path/source.pb && -s $dir/$report_file ]]; then
            state=recorded
        elif [[ $rc != - && $rc != 0 && ! -s $path/proof.txt ]]; then
            state=failed
        elif [[ $rc == - && ! -d $path ]]; then
            state=pending
        else
            state=incomplete
        fi
        # A fork can copy a prior stage verbatim. Check those copies, then
        # credit only the producing directory named in the archived command.
        shared=-
        if [[ $dir == d4/forks/* && $state == recorded && -s $dir/$command_file ]]; then
            cmd=$(<"$dir/$command_file")
            if [[ $cmd =~ [[:space:]]--out[[:space:]][^[:space:]]*/(d4/forks/[a-zA-Z0-9_-]+/[a-zA-Z0-9_-]+/run)($|[[:space:]]) &&
                  ${BASH_REMATCH[1]} != "$path" ]]; then
                shared=${BASH_REMATCH[1]}
                for file in proof.txt source.pb RESULT.json; do
                    cmp -- "$path/$file" "$shared/$file" || die "changed shared stage $dir"
                done
                cmp -- "$dir/$report_file" "${shared%/run}/$report_file" || die "changed shared replay $dir"
                state=shared
            fi
        fi
        if [[ $mode == audit ]]; then
            wrapper=-
            if [[ -s $dir.code ]]; then wrapper=$(<"$dir.code")
            elif [[ $dir == d4/forks/* && -s ${dir%/*}.code ]]; then wrapper=$(<"${dir%/*}.code"); fi
            control "$path" "$state" "$rc" "$wrapper" "$shared"
        elif [[ $state == recorded ]]; then
            control "$path"
        elif [[ $mode == strict && $state == incomplete ]]; then
            die "incomplete R19 control $path"
        fi
    done
)

stage_certificate() {
    local src=$1 dest=$2 file
    [[ -d $src && $(realpath -e -- "$src") == "$src" ]] || die "unsafe or missing receipt $src"
    mkdir -p -- "$dest"
    for file in proof.txt source.pb witness.pb plan.txt; do
        if [[ $file == witness.pb || $file == plan.txt ]]; then
            [[ -e $src/$file || -L $src/$file ]] || continue
        fi
        [[ -f $src/$file && -s $src/$file && ! -L $src/$file ]] || die "invalid receipt file $src/$file"
        cp --no-dereference -- "$src/$file" "$dest/"
    done
    [[ -z $(find "$dest" ! -type d ! -type f -print -quit) ]] || die 'nonregular proof file'
}

# The two older checkpoints have different literals from the cold runs.
# The Startmat certificate pairs the founder with an external witness.
check_literal() {
    local id=$1 path=$2 source=$3 witness=$4 literal
    [[ $id == Startmat || $witness == - ]] || die "unexpected witness for $path"
    case $path in
        d1/prepared-*/run) literal=a035ef1e5a6b4e2b40b92634bb5926d1a556e4b2e977af0e0aafab1f2edafd4f ;;
        d10/structure604/*/run) literal=9d13e98730fb8ccc2763c34cddcee58e597ebbf23c1fe27d0d35c3a167110aee ;;
        comparison/certify-*/run|graft/certify-*/run)
            literal=$(row "$pin" Startmat | cut -f3)
            [[ $witness =~ ^[0-9a-f]{64}$ ]] || die 'missing Startmat witness'
            if [[ $path == comparison/certify-dc/run ]]; then
                [[ $witness == ccb3e418e36e1438c2699b699da14064645b5b7f1461b4d099ac24c7ac1093dd ]] ||
                    die 'wrong R18 mixed witness'
            fi ;;
        *) literal=$(row "$here/R18-cold-solutions.tsv" "$id" | cut -f10) ;;
    esac
    [[ $source == "$literal" ]] || die "wrong literal for $path"
}

# Bind each nomination to the original independent check, including the
# staged source and proof hashes omitted by the refit producer.
check_control_report() {
    local path=$1 report=$2 dir=$new/${1%/run} command_file exit_file report_file keys
    control_files "$path"
    keys='verified lower_available upper_available lower_bound upper_bound gap proof_version'
    [[ $(fields "$new/$path/RESULT.json" "$keys") == "$(fields "$report" "$keys")" ]] ||
        die "$path producer mismatch"
    keys+=' observations_sha256 reference_sha256 actual_ua source_sha256 proof_sha256'
    if [[ $path == comparison/* || $path == graft/* ]]; then keys+=' witness_sha256'; fi
    if [[ $path == graft/* ]]; then
        local trial=${dir##*-}
        [[ $(fields "$report" witness_sha256) == "$(digest "$new/graft/$trial/witness.pb")" ]] ||
            die "wrong graft witness $trial"
    fi
    [[ $(fields "$dir/$report_file" "$keys") == "$(fields "$report" "$keys")" ]] ||
        die "$path independent report mismatch"
}

if [[ ${BASH_SOURCE[0]} != "$0" ]]; then return 0; fi
if [[ $# == 2 && ( $1 == list || $1 == audit ) ]]; then controls "$2" "$1"; exit 0; fi
(( $# == 2 || $# == 3 )) || die 'usage: benchmark-r19-extra.sh BINARY BUNDLE_ROOT [R19_ARCHIVE]'
bin=$(realpath -e -- "$1")
out=$(realpath -e -- "$2")/extra
[[ -x $bin && -f $bin && ! -L $out ]] || die 'bad verifier or bundle'
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
create=false
if (( $# == 3 )); then
    create=true
    new=$(realpath -e -- "$3")
    controls "$new" strict > "$tmp/list"
    mkdir -- "$out"
fi
cd -- "$out"
if ! $create; then
    [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular control file'
    checksums | cmp - SHA256SUMS || die 'control checksum mismatch'
    tail -n +2 extra.tsv | cut -f1,2,7,8 > "$tmp/list"
fi
awk -F '\t' 'NF!=4 || seen[$2]++ { exit 1 } END { if(!NR) exit 1 }' "$tmp/list" || die 'bad control list'
expect extra.tsv
tab case experiment lower upper proof_sha256 verify_work origin track source_sha256 witness_sha256 UA > "$tmp/table"
while read -r id name path track; do
    [[ $(control "$path") == "$(tab "$id" "$name" "$path" "$track")" ]] || die "wrong provenance $path"
    read -r _ _ _ _ _ tree _ _ obs ref < <(row "$pin" "$id")
    if $create; then stage_certificate "$new/$path" "$name"; fi
    expect "$name"/{proof.txt,source.pb}
    literal=$(digest "$name/source.pb")
    env -i PATH=/nonexistent LC_ALL=C "$bin" verify --certificate "$name" \
        --verify-work 120000000000 --seconds 1200 --memory-mib 4096 > "$tmp/report" < /dev/null
    proof=$(digest "$name/proof.txt")
    keys='status verified lower_available upper_available observations_sha256 reference_sha256 proof_sha256 source_sha256'
    [[ $(fields "$tmp/report" "$keys") == "$(tab verified true true true "$obs" "$ref" "$proof" "$literal")" ]] ||
        die "$name proof identity"
    witness=-
    if [[ -f $name/witness.pb ]]; then
        expect "$name/witness.pb"
        witness=$(digest "$name/witness.pb")
        [[ $(fields "$tmp/report" witness_sha256) == "$witness" ]] || die "$name witness hash"
    fi
    check_literal "$id" "$path" "$literal" "$witness"
    metrics=$(fields "$tmp/report" 'lower_bound upper_bound gap actual_ua verify_work')
    read -r lower upper gap ua work <<< "$metrics"
    [[ $lower =~ ^(0|[1-9][0-9]{0,5})$ && $upper =~ ^[1-9][0-9]{0,5}$ && $lower -le $upper &&
       $gap == "$((upper-lower))" && ( $id == Startmat || $upper == "$tree" ) ]] || die "$name interval"
    if $create; then check_control_report "$path" "$tmp/report"; fi
    tab "$id" "$name" "$lower" "$upper" "$proof" "$work" "$path" "$track" "$literal" "$witness" "$ua" |
        tee -a "$tmp/table"
done < "$tmp/list"
if $create; then cp "$tmp/table" extra.tsv; else cmp "$tmp/table" extra.tsv; fi
if [[ -f $here/R19-extra.tsv ]]; then cmp extra.tsv "$here/R19-extra.tsv"; fi
check_inventory
if $create; then checksums > SHA256SUMS; fi
