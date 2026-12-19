#!/usr/bin/env bash
# R19 uses the R18 launch and stage schemas. Only matched launches on the
# frozen R18 schedule can qualify, even if a diagnostic pair hits both marks.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
base=$here/benchmark-r19-release
stages=$here/benchmark-r18-release-stages.sh
crossings=$here/benchmark-r18-release-crossings.awk
budgets=$here/R19-budgets.tsv
pin=ad89babdf744821c517ac2d9016ea4d4601cc3ee8002a489f2a00f6088cb5270
timer=$here/benchmark-r16-release-time.c
die() { echo "benchmark-r19-release: $*" >&2; exit 1; }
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
[[ $(digest "$base.tsv") == "$pin" ]] || die 'founder or target pins differ'
[[ $(digest "$budgets") == f839f758f5788edcb27c306f75017877d9f2dd7ef85f76f172e24709f108d2f8 ]] || die 'reference budgets differ'
[[ $(digest "$here/bench-json.awk") == 15e17a4983cc21752bb0b0ab01e6e42234cdddf2aebd259e80874f5533cbad79 ]] || die 'scalar reader differs'
lookup() {
    local row
    row=$(awk -F '\t' -v id="$1" 'NR>1 && $1==id{print; n++} END{if(n!=1)exit 1}' "$base.tsv") ||
        die "unknown case $1 (expected d1..d10 or Startmat)"
    IFS=$'\t' read -r label origin source_sha initial opening_ua target lb native obs ref <<<"$row"
}
# The solution checker recomputes witness_total on the literal witness
# including UA. upper_bound may name another owner and is never substituted.
checked_keys='controller status verified globally_optimal lower_bound upper_bound gap lower_owner upper_owner source_sha256 witness witness_total actual_UA witness_sha256 observations_sha256 reference_sha256 proof_sha256'
cost_keys='profile seconds memory_mib prior resume work_limit verify_work_limit work verify_work elapsed_ns profile_work guidance_work intake_ns optimized closed_early pilot_limited optimization_seconds optimization_ns'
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
run() {
    (( $# == 8 || $# == 9 )) || die 'usage: run BIN CASE NEW_DIR SECONDS THREADS MEMORY_MIB WORK VERIFY_WORK [SEED]'
    local bin src sha elapsed cpus seed=${9-799403361} f manifest
    seed_ok "$seed" || die 'expected an unsigned 64-bit decimal seed'
    [[ $(digest "$timer") == df5f6aa7ee989a7ee59270b3e99f4883a958374c7d092474484b21cfe0743950 ]] || die 'time helper differs'
    bin=$(realpath -e -- "$1")
    [[ -x $bin && -f $bin ]] || die 'need an executable'
    lookup "$2"
    src=$(realpath -e -- "${OGI_RESULTS:-$HOME/github/ogi-phylo-results}/$origin")
    [[ $(digest "$src") == "$source_sha" ]] || die "wrong original founder for $label"
    for elapsed in "${@:4:5}"; do [[ $elapsed =~ ^[1-9][0-9]{0,17}$ ]] || die 'bad allowance'; done
    cpus=$(awk '/^Cpus_allowed_list:/{print $2}' /proc/self/status)
    sha=$(digest "$bin")
    if [[ $mode == finish ]]; then
        # A complete measurement can outlive an interrupted harness. Never
        # rerun the timed solve or change its identity, even after failure.
        cd -- "$3"
        [[ ! -e SHA256SUMS && -s solve.time ]] || die 'finish requires an unsealed measured solve'
        [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular archive entry'
        tab "$label" "$(cut -f2 request.tsv)" "$sha" "${@:4:5}" "$cpus" "$seed" | cmp - request.tsv
        for f in "$base".{sh,tsv} "$budgets" "$timer" "$here/bench-json.awk"; do cmp "$f" "${f##*/}"; done
        measurement solve.time >/dev/null
    else
        mkdir -- "$3"
        cd -- "$3"
        cp -- "$base".{sh,tsv} "$budgets" "$timer" "$here/bench-json.awk" .
        "${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror benchmark-r16-release-time.c -o measure
        tab "$label" "$(cat /proc/sys/kernel/random/uuid)" "$sha" "${@:4:5}" "$cpus" "$seed" > request.tsv
    fi
    local limits=(--seconds "$4" --memory-mib "$6" --verify-work "$8")
    local solve=("$bin" solve --profile frontier --source "$src" --out "$PWD/solution" --threads "$5" --seed "$seed" --work "$7" "${limits[@]}")
    local verify=("$bin" verify --solution "$PWD/solution" "${limits[@]}")
    commands() {
        printf 'taskset -c %q env -i PATH=/nonexistent LC_ALL=C ' "$cpus"; printf '%q ' "${solve[@]}"; echo
        printf 'taskset -c %q env -i PATH=/nonexistent LC_ALL=C ' "$cpus"; printf '%q ' "${verify[@]}"; echo
    }
    if [[ $mode == finish ]]; then
        commands | cmp - commands
    else
        commands > commands
        ./measure solve.time "${solve[@]}" >solve.json 2>solve.err
    fi
    case "$(cut -f1 solve.time)" in
        0|3)
            if [[ ! -e replay.time ]]; then
                if [[ $mode == finish ]]; then
                    # Preserve any partial replay output and build a fresh
                    # timer from the frozen source before executing it.
                    local backup
                    backup=$(mktemp -d ./interrupted.XXXXXXXX)
                    for f in replay.json replay.err measure; do
                        if [[ -e $f ]]; then mv "$f" "$backup/"; fi
                    done
                    "${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror "$timer" -o measure
                fi
                ./measure replay.time "${verify[@]}" >replay.json 2>replay.err
            fi ;;
    esac
    [[ $(digest "$bin") == "$sha" && $(digest "$src") == "$source_sha" ]] || die 'binary or founder changed during run'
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
    (( $# >= 2 )) || die 'usage: collect NEW_DIR RUN_DIR...'
    local dir out
    mkdir -- "$1"
    out=$(realpath -e -- "$1")
    shift
    header > "$out/runs.tsv"
    tab trial manifest_sha256 path > "$out/inputs.tsv"
    tab case trial file counter value > "$out/components.tsv"
    for dir in "$@"; do
        dir=$(realpath -e -- "$dir")
        [[ $dir != *$'\t'* && $dir != *$'\n'* ]] || die 'bad archive path'
        (
            cd -- "$dir"
            inventory | cmp - SHA256SUMS || die "corrupt run $dir"
            render 2>/dev/null | cmp - run.tsv || die "inconsistent run $dir"
            tail -n +2 run.tsv >> "$out/runs.tsv"
            tab "$(cut -f2 request.tsv)" "$(digest SHA256SUMS)" "$dir" >> "$out/inputs.tsv"
            components >> "$out/components.tsv"
        )
    done
    # Keep every checked launch and every failure in both views. The
    # stage reader supports old RUN.json records for harness testing.
    "$stages" "$@" > "$out/stages.tsv"
    cd "$out"
    cp -- "$base".{awk,sh,tsv} "$budgets" "$stages" "$crossings" \
        "$here"/{bench-json.awk,benchmark-r16-stages.sh} .
    awk -f benchmark-r19-release.awk benchmark-r19-release.tsv R19-budgets.tsv runs.tsv
    awk -f benchmark-r18-release-crossings.awk benchmark-r19-release.tsv runs.tsv stages.tsv > crossings.tsv
    inventory > SHA256SUMS
    cat gates.tsv summary.tsv
    if [[ $mode == strict && $(tail -n1 summary.tsv | cut -f1) != PASS ]]; then exit 3; fi
}
# Linux canonicalizes lists such as 2,3 to 2-3. Refuse a silent reduction
# of a user's requested mask when a CPU is offline or outside a cpuset.
affinity() {
    local granted
    granted=$(taskset -c "$1" awk '/^Cpus_allowed_list:/{print $2}' /proc/self/status) ||
        die "cannot use CPU list $1"
    awk -v request="$1" -v actual="$granted" '
        function parse(s,mask,    n,j,k,i,ip,a,last){
            n=split(s,a,",")
            for(j=1;j<=n;j++){
                k=split(a[j],ip,"-")
                last=ip[k]+0
                if(ip[1]+0>last || last>1048575)exit 1
                for(i=ip[1]+0;i<=last;i++)mask[i]=1
            }
        }
        BEGIN{
            parse(request,want);parse(actual,have)
            for(i in want)if(!(i in have))exit 1
            for(i in have)if(!(i in want))exit 1
        }' || die "CPU list $1 reduced to $granted"
    printf '%s\n' "$granted"
}
serial() {
    (( $# == 3 )) || die 'usage: serial BIN BUDGETS.tsv NEW_ROOT'
    local bin schedule root runner panel id cpus seconds threads memory work verify seed source launch rc granted
    local -a trials=() all=()
    bin=$(realpath -e -- "$1")
    schedule=$(realpath -e -- "$2")
    [[ -x $bin && -f $bin ]] || die 'need an executable'
    export OGI_RESULTS
    OGI_RESULTS=$(realpath -e -- "${OGI_RESULTS:-$HOME/github/ogi-phylo-results}")
    mkdir -- "$3"
    root=$(realpath -e -- "$3")
    cd -- "$root"
    mkdir program cold repeat
    cp -- "$bin" program/larch3
    cp -- "$schedule" budgets.tsv
    cp -- "$base".{sh,tsv,awk} "$budgets" "$stages" "$crossings" "$timer" \
        "$here"/{bench-json.awk,benchmark-r16-stages.sh} program/
    runner=$root/program/benchmark-r19-release.sh
    sha256sum budgets.tsv program/* > inputs.sha256

    # Validate the entire schedule before starting the first expensive job.
    # A subset may be used for diagnostics, but never qualifies the suite.
    awk -F '\t' '
        NR==1{
            if($0!="case\tcpus\tseconds\tthreads\tmemory_mib\twork\tverify_work\tseed")exit 1
            next
        }
        NF!=8||$1!~/^(d[1-9]|d10|Startmat)$/||seen[$1]++{exit 1}
        $2!~/^[0-9]+(-[0-9]+)?(,[0-9]+(-[0-9]+)?)*$/{exit 1}
        {for(i=3;i<=7;i++)if($i!~/^[1-9][0-9]{0,17}$/)exit 1}
        END{if(NR<2)exit 1}' budgets.tsv || die 'invalid schedule header, labels or allowances'
    while IFS=$'\t' read -r id cpus seconds threads memory work verify seed; do
        seed_ok "$seed" || die "invalid seed for $id"
        lookup "$id"
        source=$(realpath -e -- "$OGI_RESULTS/$origin")
        [[ $(digest "$source") == "$source_sha" ]] || die "wrong original founder for $id"
        granted=$(affinity "$cpus")
        tab "$id" "$granted" "$seconds" "$threads" "$memory" "$work" "$verify" "$seed"
    done < <(awk 'NR>1{print}' budgets.tsv) > normalized.tsv
    awk -F '\t' 'NF!=8 || $2==""{exit 1} END{if(!NR)exit 1}' normalized.tsv || die 'schedule cannot be applied'
    sha256sum normalized.tsv >> inputs.sha256
    for panel in cold repeat; do
        trials=()
        while IFS=$'\t' read -r id cpus seconds threads memory work verify seed; do
            sha256sum --quiet -c inputs.sha256
            launch=$root/$panel/$id
            printf 'Starting %s/%s on CPUs %s\n' "$panel" "$id" "$cpus" >&2
            taskset -c "$cpus" "$runner" run "$root/program/larch3" "$id" "$launch" \
                "$seconds" "$threads" "$memory" "$work" "$verify" "$seed" </dev/null
            [[ $(cut -f9 "$launch/request.tsv") == "$cpus" ]] || die "affinity changed for $id"
            trials+=("$launch"); all+=("$launch")
        done < normalized.tsv
        "$runner" collect "$root/$panel-report" "${trials[@]}"
    done
    rc=0
    "$runner" strict "$root/report" "${all[@]}" || rc=$?
    (( rc == 0 || rc == 3 )) || return "$rc"
    cp -- report/{stages,crossings}.tsv .
    sha256sum --quiet -c inputs.sha256
    sha256sum inputs.sha256 stages.tsv crossings.tsv cold/*/SHA256SUMS repeat/*/SHA256SUMS \
        cold-report/SHA256SUMS repeat-report/SHA256SUMS report/SHA256SUMS > SHA256SUMS
    return "$rc"
}
mode=${1:-}
case "$mode" in
    finish) shift; run "$@" ;;
    run|collect|strict|serial) shift; "${mode/strict/collect}" "$@" ;;
    *) die 'usage: run|finish BIN CASE DIR SECONDS THREADS MEMORY_MIB WORK VERIFY_WORK [SEED] | collect NEW_DIR RUN_DIR... | strict NEW_DIR RUN_DIR... | serial BIN BUDGETS.tsv NEW_ROOT' ;;
esac
