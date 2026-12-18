#!/usr/bin/env bash
# One cold founder, no optimizer or certificate imports. Each run gets a
# separate directory and a fresh verifier process with an empty search path.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
base=$here/benchmark-r16-release
pin=1af7ae891f55d7c2564f7183afedfdb9451d0c18c33f5f9cbe084aa5d6a67374
die() { echo "benchmark-r16-release: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
digest() { sha256sum < "$1" | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
inventory() {
    [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular archive entry'
    find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 -r sha256sum
}
[[ $(digest "$base.tsv") == "$pin" ]] || die 'founder or target pins differ'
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
cost_keys='profile seconds memory_mib prior work_limit verify_work_limit work verify_work elapsed_ns profile_work guidance_work intake_ns optimized closed_early pilot_limited optimization_seconds optimization_ns'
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
    local row profile seconds memory prior cap vcap work verification elapsed profile_work guide intake ran early limited budget search
    row=$(fields solution/RUN.json "$cost_keys") || return 1
    IFS=$'\t' read -r profile seconds memory prior cap vcap work verification elapsed profile_work guide intake ran early limited budget search <<<"$row"
    [[ $profile == frontier && $seconds == "$duration" && $memory == "$mib" && $prior == false &&
       $cap == "$producer" && $vcap == "$verifier" && $ran =~ ^(true|false)$ &&
       $early =~ ^(true|false)$ && $limited =~ ^(true|false)$ ]] || return 1
    for n in "$work" "$verification" "$elapsed" "$profile_work" "$guide" "$intake" "$budget" "$search"; do
        [[ $n =~ ^(0|[1-9][0-9]{0,17})$ ]] || return 1
    done
    (( work <= producer && verification <= verifier && search <= elapsed && budget <= duration )) || return 1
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
        source_sha256 observations_sha256 reference_sha256 witness_sha256 proof_sha256 evidence_sha256
}
# Derive the row anew during collection. A failed trial always retains its
# process measurements but never contributes either endpoint to a gate.
render() {
    local id trial binary duration threads mib producer verifier cpus extra value
    local times replay solver_rc replay_rc status tree ua lower upper gap lower_owner upper_owner wit proof evidence costs
    local dt=- dl=- tree_gate=FAIL lower_gate=FAIL native_gate=FAIL both=FAIL
    IFS=$'\t' read -r id trial binary duration threads mib producer verifier cpus extra < request.tsv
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
        "$costs" "$times" "$replay" "$source_sha" "$obs" "$ref" "$wit" "$proof" "$evidence"
}
run() {
    (( $# == 8 )) || die 'usage: run BIN CASE NEW_DIR SECONDS THREADS MEMORY_MIB WORK VERIFY_WORK'
    local bin src sha elapsed cpus
    bin=$(realpath -e -- "$1")
    [[ -x $bin && -f $bin ]] || die 'need an executable'
    lookup "$2"
    src=$(realpath -e -- "${OGI_RESULTS:-$HOME/github/ogi-phylo-results}/$origin")
    [[ $(digest "$src") == "$source_sha" ]] || die "wrong original founder for $label"
    for elapsed in "${@:4}"; do [[ $elapsed =~ ^[1-9][0-9]{0,17}$ ]] || die 'bad allowance'; done
    mkdir -- "$3"
    cd -- "$3"
    cp -- "$base".{sh,tsv} "$base-time.c" "$here/bench-json.awk" .
    "${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror benchmark-r16-release-time.c -o measure
    cpus=$(awk '/^Cpus_allowed_list:/{print $2}' /proc/self/status)
    sha=$(digest "$bin")
    tab "$label" "$(cat /proc/sys/kernel/random/uuid)" "$sha" "${@:4}" "$cpus" > request.tsv
    local limits=(--seconds "$4" --memory-mib "$6" --verify-work "$8")
    local solve=("$bin" solve --profile frontier --source "$src" --out "$PWD/solution" --threads "$5" --work "$7" "${limits[@]}")
    local verify=("$bin" verify --solution "$PWD/solution" "${limits[@]}")
    {
        printf 'taskset -c %q env -i PATH=/nonexistent LC_ALL=C ' "$cpus"; printf '%q ' "${solve[@]}"; echo
        printf 'taskset -c %q env -i PATH=/nonexistent LC_ALL=C ' "$cpus"; printf '%q ' "${verify[@]}"; echo
    } > commands
    ./measure solve.time "${solve[@]}" >solve.json 2>solve.err
    case "$(cut -f1 solve.time)" in
        0|3) ./measure replay.time "${verify[@]}" >replay.json 2>replay.err ;;
    esac
    [[ $(digest "$bin") == "$sha" && $(digest "$src") == "$source_sha" ]] || die 'binary or founder changed during run'
    render > run.tsv 2>audit.err
    inventory > SHA256SUMS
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
        if(k ~ /(^work$|_work$|_ns$|_bytes$|_seconds$|^(pilot_limited|optimized|refine|plateau_ran|horizon|resume|proof_stages|winner)$)/ &&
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
    cd "$out"
    cp -- "$base".{awk,sh,tsv} "$here/bench-json.awk" .
    awk -f benchmark-r16-release.awk benchmark-r16-release.tsv runs.tsv
    inventory > SHA256SUMS
    cat gates.tsv summary.tsv
    if [[ $mode == strict && $(tail -n1 summary.tsv | cut -f1) != PASS ]]; then exit 3; fi
}
mode=${1:-}
case "$mode" in
    run|collect|strict) shift; "${mode/strict/collect}" "$@" ;;
    *) die 'usage: run BIN CASE NEW_DIR SECONDS THREADS MEMORY_MIB WORK VERIFY_WORK | collect NEW_DIR RUN_DIR... | strict NEW_DIR RUN_DIR...' ;;
esac
