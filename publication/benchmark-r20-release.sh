#!/usr/bin/env bash
# One installed binary and two disjoint ten-founder tests. The public solve
# receives no numeric options. Its expected defaults are audited from output.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
base=$here/benchmark-r20-release
stages=$here/benchmark-r18-release-stages.sh
crossings=$here/benchmark-r18-release-crossings.awk
budgets=$here/R20-budgets.tsv
public=$here/R20-public.tsv
pin=f58f2ea9a2d82e8a05628c0d5a7ae7663539e2f8ad3fa0fe31f81ff3dbfe4540
timer=$here/benchmark-r16-release-time.c
die() { echo "benchmark-r20-release: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
digest() { sha256sum < "$1" | cut -d' ' -f1; }
seed_ok() {
    [[ $1 =~ ^(0|[1-9][0-9]{0,19})$ && ( ${#1} -lt 20 || $1 < 18446744073709551616 ) ]]
}
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
inventory() {
    [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular archive entry'
    find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 -r sha256sum
}
tools=("$base".{sh,tsv,awk} "$budgets" "$public" "$timer" "$stages" "$crossings"
       "$here"/{bench-json.awk,benchmark-r16-stages.sh})
[[ $(digest "$public") == e9b3c8ccdd997028ab79edad5fe4e328e5c15ae8726cd8d09d16ad2500443414 ]] || die 'public defaults differ'
[[ $(digest "$timer") == df5f6aa7ee989a7ee59270b3e99f4883a958374c7d092474484b21cfe0743950 ]] || die 'time helper differs'
[[ $(digest "$base.tsv") == "$pin" ]] || die 'founder or target pins differ'
[[ $(digest "$budgets") == 3c62b19bbd287c66a900ee5ebb468093ee426b776f2afd2529085d46df5b46ad ]] || die 'reference budgets differ'
[[ $(digest "$here/bench-json.awk") == 15e17a4983cc21752bb0b0ab01e6e42234cdddf2aebd259e80874f5533cbad79 ]] || die 'scalar reader differs'
lookup() {
    local row
    row=$(awk -F '\t' -v id="$1" 'NR>1 && $1==id{print; n++} END{if(n!=1)exit 1}' "$base.tsv") ||
        die "unknown case $1 (expected d1..d10)"
    IFS=$'\t' read -r label origin source_sha initial opening_ua target lb native obs ref <<<"$row"
}
# The solution checker recomputes witness_total on the literal witness
# including UA. upper_bound may name another owner and is never substituted.
checked_keys='controller status verified globally_optimal lower_bound upper_bound gap lower_owner upper_owner source_sha256 witness witness_total actual_UA witness_sha256 observations_sha256 reference_sha256 proof_sha256'
cost_keys='profile seconds memory_mib prior resume work_limit verify_work_limit work verify_work elapsed_ns profile_work guidance_work intake_ns optimized closed_early pilot_limited optimization_seconds optimization_ns'
# Reconcile the component receipts with the independently replayed solution.
# Certificate wins lower ties and witness.pb wins upper ties.
owners() {
    local part path row component proof_hash lower_ok upper_ok lower upper
    local low=-1 high=$literal low_name=- high_name=witness.pb
    for part in certificate evidence; do
        path=solution/$part/RESULT.json
        if [[ $part == evidence && $evidence == - ]]; then continue; fi
        component=$wit
        proof_hash=$proof
        if [[ $part == evidence ]]; then
            component=$(digest solution/evidence/source.pb) || return 1
            proof_hash=$evidence
        fi
        row=$(fields "$path" 'verified source_sha256 observations_sha256 reference_sha256 proof_sha256') || return 1
        [[ $row == "$(tab true "$component" "$obs" "$ref" "$proof_hash")" ]] || return 1
        row=$(fields "$path" 'lower_available upper_available') || return 1
        IFS=$'\t' read -r lower_ok upper_ok <<<"$row"
        [[ $lower_ok =~ ^(true|false)$ && $upper_ok =~ ^(true|false)$ ]] || return 1
        if [[ $lower_ok == true ]]; then
            lower=$(fields "$path" lower_bound) || return 1
            [[ $lower =~ ^(0|[1-9][0-9]{0,11})$ ]] || return 1
            if (( lower > low )); then low=$lower; low_name=$part; fi
        fi
        if [[ $upper_ok == true ]]; then
            upper=$(fields "$path" upper_bound) || return 1
            [[ $upper =~ ^(0|[1-9][0-9]{0,11})$ ]] || return 1
            if (( upper < high )); then high=$upper; high_name=$part; fi
        fi
    done
    [[ $low == "$lo" && $high == "$hi" && $low_name == "$low_owner" && $high_name == "$high_owner" ]]
}
check_result() {
    local row controller status verified optimal lo hi gap low_owner high_owner src file literal ua wit named reference proof
    local expected=bounded closed=false code=3 evidence=-
    cmp -s solve.json replay.json && cmp -s solve.json solution/RESULT.json || return 1
    row=$(fields replay.json "$checked_keys") || return 1
    IFS=$'\t' read -r controller status verified optimal lo hi gap low_owner high_owner src file literal ua wit named reference proof <<<"$row"
    for n in "$lo" "$hi" "$gap" "$literal" "$ua"; do
        [[ $n =~ ^(0|[1-9][0-9]{0,11})$ ]] || return 1
    done
    if (( lo == hi )); then expected=optimal; closed=true; code=0; fi
    [[ $controller == solve && $verified == true && $status == "$expected" && $optimal == "$closed" &&
       $solver_rc == "$code" && $replay_rc == 0 && $named == "$obs" && $reference == "$ref" &&
       $src == "$source_sha" && $file == witness.pb && $wit == "$(digest solution/witness.pb)" &&
       $src == "$(digest solution/source.pb)" && $proof == "$(digest solution/certificate/proof.txt)" &&
       $low_owner =~ ^(certificate|evidence)$ && $high_owner =~ ^(witness\.pb|certificate|evidence)$ ]] || return 1
    cmp -s solution/certificate/source.pb solution/witness.pb || return 1
    (( lo <= hi && hi <= literal && ua <= literal && hi - lo == gap && lo <= target && hi >= lb )) || return 1
    [[ $high_owner != witness.pb || $literal == "$hi" ]] || return 1
    if [[ -d solution/evidence ]]; then
        evidence=$(digest solution/evidence/proof.txt) || return 1
        [[ $(fields replay.json 'evidence_proof_sha256 evidence_source_sha256') == \
           "$(tab "$evidence" "$(digest solution/evidence/source.pb)")" ]] || return 1
    else
        [[ $low_owner != evidence && $high_owner != evidence ]] || return 1
    fi
    owners || return 1
    tab "$status" "$literal" "$ua" "$lo" "$hi" "$gap" "$low_owner" "$high_owner" "$wit" "$proof" "$evidence"
}
check_cost() {
    local row profile seconds memory prior resume cap vcap work verification elapsed profile_work guide intake ran early limited budget search
    row=$(fields solution/RUN.json "$cost_keys") || return 1
    IFS=$'\t' read -r profile seconds memory prior resume cap vcap work verification elapsed profile_work guide intake ran early limited budget search <<<"$row"
    [[ $profile == frontier && $seconds == "$duration" && $memory == "$mib" && $prior == false && $resume == false &&
       $cap == "$producer" && $vcap == "$verifier" && $ran =~ ^(true|false)$ &&
       $early =~ ^(true|false)$ && $limited =~ ^(true|false)$ ]] || return 1
    for n in "$work" "$verification" "$elapsed" "$profile_work" "$guide" "$intake" "$budget" "$search"; do
        [[ $n =~ ^(0|[1-9][0-9]{0,17})$ ]] || return 1
    done
    (( work <= producer && verification <= verifier && search <= elapsed && budget <= duration )) || return 1
    if [[ $ran == true ]]; then
        # Inspect the optimizer's actual settings, including the complete
        # uint64 seed text. Validate the entire JSON before extracting them.
        local settings
        settings=$(awk -f "$here/bench-json.awk" -f - solution/optimization/RESULT.json <<'AWK'
{ raw=raw $0 }
END {
    if(data["controller"]!="optimize"||!("settings" in data)||
       !match(raw,/"settings"[[:space:]]*:[[:space:]]*(\{[^{}]*\})/,part))exit 1
    delete names;delete data;input=part[1];item(1)
    printf "%s\t%s\t%s\n",data["threads"],data["seed"],data["donors"]
}
AWK
        ) || return 1
        [[ $settings == "$(tab "$threads" "$seed" 0)" ]] || return 1
    fi
    tab "$work" "$verification" "$elapsed" "$profile_work" "$guide" "$intake" "$ran" "$early" "$limited" "$budget" "$search"
}
measurement() {
    local row
    row=$(awk -F '\t' 'NF!=7{exit 1} {for(i=1;i<=NF;i++)if($i!~/^[0-9]+$/)exit 1;print} END{if(NR!=1)exit 1}' "$1") || return 1
    printf '%s\n' "$row"
}
header() {
    tab case trial binary_sha256 seconds threads memory_mib work_limit verify_limit cpus initial initial_UA \
        tree_target lower_target native_target status tree UA lower upper gap tree_delta lower_delta \
        tree_gate lower_gate native_gate both lower_owner upper_owner \
        work verify_work elapsed_ns profile_work guidance_work intake_ns optimized closed_early pilot_limited optimization_seconds optimization_ns \
        solve_rc solve_wall_ns solve_user_us solve_system_us solve_rss_kib solve_inblocks solve_outblocks \
        replay_rc replay_wall_ns replay_user_us replay_system_us replay_rss_kib replay_inblocks replay_outblocks \
        source_sha256 observations_sha256 reference_sha256 witness_sha256 proof_sha256 evidence_sha256 seed
}
# Derive the row anew during collection. A failed trial always retains its
# process measurements but never contributes either endpoint to a gate.
render() {
    local id trial binary duration threads mib producer verifier cpus extra value seed
    local times replay solver_rc replay_rc status tree ua lower upper gap lower_owner upper_owner wit proof evidence costs
    local dt=- dl=- tree_gate=FAIL lower_gate=FAIL native_gate=FAIL both=FAIL
    IFS=$'\t' read -r id trial binary duration threads mib producer verifier cpus seed extra < request.tsv
    seed_ok "$seed" || die 'bad request seed'
    [[ $(wc -l <request.tsv) == 1 && $(cut -f10 request.tsv) == "$seed" ]] || die 'bad request shape'
    [[ ! $extra && $trial =~ ^[0-9a-f-]{36}$ && $binary =~ ^[a-f0-9]{64}$ && $cpus =~ ^[0-9,-]+$ ]] || die 'bad request'
    for value in "$duration" "$threads" "$mib" "$producer" "$verifier"; do
        [[ $value =~ ^[1-9][0-9]{0,17}$ ]] || die 'bad allowance'
    done
    lookup "$id"
    times=$(measurement solve.time)
    solver_rc=${times%%$'\t'*}
    replay=$(tab - - - - - - -)
    replay_rc=-
    costs=$(tab - - - - - - - - - - -)
    value=$(tab - - - - - - - - - - -)
    status=SOLVE_FAILED
    if [[ $solver_rc == 0 || $solver_rc == 3 ]]; then
        replay=$(measurement replay.time)
        replay_rc=${replay%%$'\t'*}
        if [[ $replay_rc != 0 ]]; then
            status=REPLAY_FAILED
        elif ! value=$(check_result); then
            status=INVALID_RESULT
        else
            IFS=$'\t' read -r status tree ua lower upper gap lower_owner upper_owner wit proof evidence <<<"$value"
        fi
        local recorded
        if recorded=$(check_cost); then
            costs=$recorded
        elif [[ $status == bounded || $status == optimal ]]; then
            status=INVALID_COST
        fi
    fi
    if [[ $status == bounded || $status == optimal ]]; then
        dt=$((tree-target)); dl=$((lower-lb))
        if (( tree <= target )); then tree_gate=PASS; fi
        if (( lower >= lb )); then lower_gate=PASS; fi
        if (( lower >= native )); then native_gate=PASS; fi
        if [[ $tree_gate == PASS && $lower_gate == PASS ]]; then both=PASS; fi
    else
        tree=- ua=- lower=- upper=- gap=- lower_owner=- upper_owner=- wit=- proof=- evidence=-
    fi
    header
    tab "$id" "$trial" "$binary" "$duration" "$threads" "$mib" "$producer" "$verifier" "$cpus" \
        "$initial" "$opening_ua" "$target" "$lb" "$native" "$status" "$tree" "$ua" "$lower" "$upper" "$gap" \
        "$dt" "$dl" "$tree_gate" "$lower_gate" "$native_gate" "$both" "$lower_owner" "$upper_owner" \
        "$costs" "$times" "$replay" "$source_sha" "$obs" "$ref" "$wit" "$proof" "$evidence" "$seed"
}
# Both profiles keep the same mask per case. Only comparison transmits
# resource options. The public row records the native command's defaults.
schedule() {
    local row
    lookup "$1"
    row=$(awk -F '\t' -v id="$1" 'NR>1 && $1==id{print; n++} END{if(n!=1)exit 1}' "$budgets") ||
        die "missing budget for $1"
    IFS=$'\t' read -r label cpus duration threads mib producer verifier seed <<<"$row"
    if [[ $mode == public ]]; then
        IFS=$'\t' read -r duration threads mib producer verifier seed < <(tail -n1 "$public")
    fi
}
affinity() {
    local actual
    actual=$(taskset -c "$cpus" awk '/^Cpus_allowed_list:/{print $2}' /proc/self/status)
    [[ $actual == "$cpus" ]] || die "CPU mask $cpus reduced to $actual"
}
founder() {
    src=$(realpath -e -- "${OGI_RESULTS:-$HOME/github/ogi-phylo-results}/$origin")
    [[ $(digest "$src") == "$source_sha" ]] || die "wrong original founder for $label"
}
arguments() {
    local input=$src
    [[ $panel == cold || $panel == repeat ]] || die 'expected cold or repeat'
    [[ $bin == /* && $src == /* && $dest == /*/solution && $bin$src$dest != *$'\t'* &&
       $bin$src$dest != *$'\n'* ]] || die 'invalid recorded paths'
    if [[ $panel == repeat ]]; then
        [[ $src == "${dest%/*}/$trial.pb" && $(digest "$trial.pb") == "$source_sha" ]] ||
            die 'wrong renamed repeat input'
        # Do not expose the case through a parent directory in the repeat argv.
        input=$trial.pb
    else
        [[ $src == */"$origin" ]] || die 'wrong cold input path'
    fi
    solve=("$bin" solve --profile frontier --source "$input" --out solution)
    if [[ $mode == comparison ]]; then
        solve+=(--seconds "$duration" --threads "$threads" --seed "$seed" --memory-mib "$mib"
                --work "$producer" --verify-work "$verifier")
    fi
    verify=("$bin" verify --solution solution --seconds 1200 --memory-mib 8192 --verify-work 120000000000)
}
commands() {
    printf 'taskset -c %q env -i PATH=/nonexistent LC_ALL=C ' "$cpus"; printf '%q ' "${solve[@]}"; echo
    printf 'taskset -c %q env -i PATH=/nonexistent LC_ALL=C ' "$cpus"; printf '%q ' "${verify[@]}"; echo
}
request() {
    tab "$label" "$trial" "$sha" "$duration" "$threads" "$mib" "$producer" "$verifier" "$cpus" "$seed"
}
launch() { tab "$label" "$trial" "$mode" "$panel" "$source_sha" "${src##*/}"; }
paths() { tab "$bin" "$src" "$dest"; }
audit_launch() {
    local f
    [[ $trial =~ ^[a-f0-9]{8}-([a-f0-9]{4}-){3}[a-f0-9]{12}$ ]] || die 'invalid trial id'
    for f in "${tools[@]}"; do cmp -- "$f" "${f##*/}"; done
    request | cmp - request.tsv
    launch | cmp - launch.tsv
    paths | cmp - paths.tsv
    commands | cmp - commands
}
run() {
    (( $# == 4 )) || die 'usage: run|finish MODE BIN CASE PANEL DIR'
    local bin src sha dest trial panel=$3 f manifest
    local -a solve verify
    bin=$(realpath -e -- "$1")
    [[ -x $bin && -f $bin ]] || die 'need an executable'
    [[ $panel == cold || $panel == repeat ]] || die 'expected cold or repeat'
    schedule "$2"
    affinity
    founder
    sha=$(digest "$bin")
    if [[ $op == finish ]]; then
        cd -P -- "$4"
        [[ ! -e SHA256SUMS && -s solve.time ]] || die 'finish requires an unsealed measured solve'
        [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular archive entry'
        measurement solve.time >/dev/null
        trial=$(cut -f2 request.tsv)
    else
        mkdir -- "$4"
        cd -P -- "$4"
        cp -- "${tools[@]}" .
        "${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror benchmark-r16-release-time.c -o measure
        trial=$(cat /proc/sys/kernel/random/uuid)
        if [[ $panel == repeat ]]; then cp -- "$src" "$trial.pb"; fi
    fi
    if [[ $panel == repeat ]]; then src=$PWD/$trial.pb; fi
    dest=$PWD/solution
    arguments
    if [[ $op == finish ]]; then
        audit_launch
    else
        request > request.tsv
        launch > launch.tsv
        paths > paths.tsv
        commands > commands
        taskset -c "$cpus" ./measure solve.time "${solve[@]}" </dev/null >solve.json 2>solve.err
    fi
    case "$(cut -f1 solve.time)" in
        0|3)
            if [[ ! -e replay.time ]]; then
                if [[ $op == finish ]]; then
                    # Keep partial outputs and never launch a second solve.
                    local backup
                    backup=$(mktemp -d ./interrupted.XXXXXXXX)
                    for f in replay.json replay.err measure; do
                        if [[ -e $f ]]; then mv "$f" "$backup/"; fi
                    done
                    "${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror "$timer" -o measure
                fi
                taskset -c "$cpus" ./measure replay.time "${verify[@]}" </dev/null >replay.json 2>replay.err
            fi ;;
    esac
    [[ $(digest "$bin") == "$sha" && $(digest "$src") == "$source_sha" ]] || die 'binary or founder changed during run'
    audit_launch
    render > run.tsv 2>audit.err
    manifest=$(mktemp ../.inventory.XXXXXXXX)
    inventory > "$manifest"
    mv "$manifest" SHA256SUMS
    cat run.tsv
}
# Keep component counters distinct. Some are parts of parent counters, and
# optimization work is in different units from certificate production.
components() {
    local id trial f
    IFS=$'\t' read -r id trial _ <request.tsv
    for f in solution/RUN.json solution/*/RESULT.json; do
        [[ -s $f ]] || continue
        # Completed stages of a failed solve still carry useful work data.
        # Never use those results to reconstruct a missing solution.
        if ! awk -v id="$id" -v trial="$trial" -f "$here/bench-json.awk" -f - "$f" <<'AWK'
END {
    for (k in data)
        if(k ~ /(^work$|_work$|_ns$|_bytes$|_seconds$|^(pilot_limited|optimized|refine|plateau_ran|horizon|resume|proof_stages|winner|screen_verify|early_floor|challenger_floor|starter_lower|starter_blocks)$)/ &&
           data[k] ~ /^([0-9]+|true|false)$/)
            printf "%s\t%s\t%s\t%s\t%s\n",id,trial,FILENAME,k,data[k]
}
AWK
        then
            tab "$id" "$trial" "$f" incomplete -
        fi
    done | sort
}
collect() {
    (( $# >= 2 )) || die 'usage: collect|strict MODE NEW_REPORT RUN_DIR...'
    local dir out id bin src dest trial sha panel
    local -a solve verify
    mkdir -- "$1"
    out=$(realpath -e -- "$1")
    shift
    header > "$out/runs.tsv"
    tab case trial mode panel founder_sha256 founder_name > "$out/launches.tsv"
    tab trial manifest_sha256 path > "$out/inputs.tsv"
    tab case trial file counter value > "$out/components.tsv"
    for dir in "$@"; do
        dir=$(realpath -e -- "$dir")
        [[ $dir != *$'\t'* && $dir != *$'\n'* ]] || die 'bad archive path'
        (
            cd -- "$dir"
            inventory | cmp - SHA256SUMS || die "corrupt run $dir"
            IFS=$'\t' read -r id trial sha _ <request.tsv
            IFS=$'\t' read -r bin src dest <paths.tsv
            panel=$(cut -f4 launch.tsv)
            schedule "$id"
            arguments
            audit_launch
            render 2>/dev/null | cmp - run.tsv || die "inconsistent run $dir"
            tail -n +2 run.tsv >> "$out/runs.tsv"
            cat launch.tsv >> "$out/launches.tsv"
            tab "$trial" "$(digest SHA256SUMS)" "$dir" >> "$out/inputs.tsv"
            components >> "$out/components.tsv"
        )
    done
    "$stages" "$@" > "$out/stages.tsv"
    cd "$out"
    cp -- "${tools[@]}" .
    awk -v mode="$mode" -f benchmark-r20-release.awk benchmark-r20-release.tsv \
        R20-budgets.tsv R20-public.tsv launches.tsv runs.tsv
    awk -f benchmark-r18-release-crossings.awk benchmark-r20-release.tsv runs.tsv stages.tsv > crossings.tsv
    inventory > SHA256SUMS
    cat gates.tsv summary.tsv
    if [[ $op == strict && $(tail -n1 summary.tsv | cut -f1) != PASS ]]; then exit 3; fi
}
serial() {
    (( $# == 2 )) || die 'usage: serial MODE BIN NEW_ROOT'
    local bin root runner panel id src rc dir
    local -a trials all=()
    bin=$(realpath -e -- "$1")
    [[ -x $bin && -f $bin ]] || die 'need an executable'
    export OGI_RESULTS
    OGI_RESULTS=$(realpath -e -- "${OGI_RESULTS:-$HOME/github/ogi-phylo-results}")
    mkdir -- "$2"
    root=$(realpath -e -- "$2")
    cd -- "$root"
    mkdir program cold repeat
    cp -- "$bin" program/larch3
    cp -- "${tools[@]}" program/
    runner=$root/program/benchmark-r20-release.sh
    sha256sum program/* > inputs.sha256
    for id in d{1..10}; do
        schedule "$id"
        affinity
        founder
    done
    for panel in cold repeat; do
        trials=()
        for id in d{1..10}; do
            sha256sum --quiet -c inputs.sha256
            dir=$root/$panel/$id
            printf 'Starting %s/%s/%s\n' "$mode" "$panel" "$id" >&2
            "$runner" run "$mode" "$root/program/larch3" "$id" "$panel" "$dir"
            trials+=("$dir"); all+=("$dir")
        done
        "$runner" collect "$mode" "$root/$panel-report" "${trials[@]}"
    done
    rc=0
    "$runner" strict "$mode" "$root/report" "${all[@]}" || rc=$?
    (( rc == 0 || rc == 3 )) || return "$rc"
    sha256sum --quiet -c inputs.sha256
    sha256sum inputs.sha256 cold/*/SHA256SUMS repeat/*/SHA256SUMS \
        cold-report/SHA256SUMS repeat-report/SHA256SUMS report/SHA256SUMS > SHA256SUMS
    return "$rc"
}
op=${1:-}
mode=${2:-}
[[ $mode == comparison || $mode == public ]] || die 'expected comparison or public as second argument'
shift 2
case "$op" in
    run|finish) run "$@" ;;
    collect|strict) collect "$@" ;;
    serial) serial "$@" ;;
    *) die 'usage: run|finish MODE BIN CASE PANEL DIR | collect|strict MODE NEW_REPORT RUN_DIR... | serial MODE BIN NEW_ROOT' ;;
esac
