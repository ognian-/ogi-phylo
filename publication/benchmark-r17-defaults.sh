#!/usr/bin/env bash
# Independent diagnostic of the documented short commands. No budgets,
# worker or seed flags. This is separate from the matched release gate.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# >= 3 )) || die 'usage: benchmark-r17-defaults.sh BINARY NEW_DIRECTORY CASE...'
bin=$(realpath -e -- "$1")
sha=$(digest "$bin")
origin=$(realpath -e -- "${OGI_RESULTS:-$HOME/github/ogi-phylo-results}")
mkdir -- "$2"
cd -- "$2"
shift 2
cpus=$(awk '/^Cpus_allowed_list:/{print $2}' /proc/self/status)
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror "$here/benchmark-r16-release-time.c" -o measure
tab case cpus binary_sha256 tree_target lower_target tree lower gap work verify_work steps solve_rc solve_wall_ns solve_rss_kib verify_rc verify_wall_ns verify_rss_kib > defaults.tsv
: > diagnostic.tsv
for id; do
    saved=$(row "$here/benchmark-r17-release.tsv" "$id")
    read -r _ path src _ _ tree lb _ obs ref <<< "$saved"
    [[ $(digest "$origin/$path") == "$src" ]] || die 'source differs'
    dir=default-$id
    mkdir -- "$dir"
    date -u
    echo "$id"
    ./measure "$dir/solve.time" "$bin" solve --profile frontier --source "$origin/$path" --out "$dir/solution" \
        > "$dir/solve.json" 2> "$dir/solve.err"
    read -r rc wall _ _ rss _ < "$dir/solve.time"
    [[ $rc == 0 || $rc == 3 ]] || die "default solve failed $id"
    ./measure "$dir/verify.time" "$bin" verify --solution "$dir/solution" \
        > "$dir/verify.json" 2> "$dir/verify.err"
    read -r checked sec _ _ mem _ < "$dir/verify.time"
    [[ $checked == 0 && $(digest "$bin") == "$sha" ]] || die "default verify failed $id"
    cmp "$dir/verify.json" "$dir/solution/RESULT.json"
    [[ $(fields "$dir/verify.json" 'verified source_sha256 observations_sha256 reference_sha256') == \
       "$(tab true "$src" "$obs" "$ref")" ]] || die 'mismatched founder'
    run=$dir/solution/RUN.json
    [[ $(fields "$run" 'profile seconds memory_mib work_limit verify_work_limit resume prior') == \
       "$(tab frontier 2400 8192 768000000000 120000000000 false false)" ]] || die 'different defaults'
    tab "$id" "$cpus" "$sha" "$tree" "$lb" "$(fields "$dir/verify.json" 'witness_total lower_bound gap')" \
        "$(fields "$run" 'work verify_work proof_stages')" "$rc" "$wall" "$rss" "$checked" "$sec" "$mem" | tee -a defaults.tsv
    tab "$dir" "$id" >> diagnostic.tsv
done
