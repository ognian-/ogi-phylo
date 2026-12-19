#!/usr/bin/env bash
# Independent founder trial for the smaller classic-first grant.
# Kept separate from both release panels.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo "usage: $0 BINARY CPU NEW_DIR" >&2; exit 2; }
bin=$(realpath -e -- "$1")
cpu=$2
dest=$3
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
IFS=$'\t' read -r name source sha _ < <(awk -F '\t' '$1=="d1"' "$here/benchmark-r20-release.tsv")
src=$(realpath -e -- "${OGI_RESULTS:-$HOME/github/ogi-phylo-results}/$source")
[[ $name == d1 && $(sha256sum <"$src" | cut -d' ' -f1) == "$sha" ]]
mkdir -- "$dest"
cd -- "$dest"
sha256sum "$bin" "$src" > inputs.sha256
invoke() {
    local stage=$1 rc=0
    shift
    local -a cmd=(taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "$bin" "$@")
    printf '%q ' "${cmd[@]}" > "$stage.cmd"
    echo >> "$stage.cmd"
    date -Is > "$stage.start"
    TIMEFORMAT='%3R %3U %3S'
    { time "${cmd[@]}" </dev/null > "$stage.json" 2> "$stage.err" || rc=$?; } 2> "$stage.time"
    date -Is > "$stage.end"
    echo "$rc" > "$stage.exit"
    (( rc == 0 )) || [[ $stage == solve && $rc == 3 ]]
}
invoke solve solve --profile frontier --source "$src" --out solution --seconds 3900 --threads 1 \
    --memory-mib 8192 --work 220000000000 --verify-work 120000000000
invoke replay verify --solution solution --seconds 1200 --memory-mib 8192 --verify-work 120000000000
cmp solve.json replay.json
sha256sum --quiet -c inputs.sha256
find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
cat replay.json
