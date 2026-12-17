#!/usr/bin/env bash
# Produce a candidate manifest or check the reviewed list. Never build or fetch.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
cd "$here/.."
mode=${1:---check}
case "$mode" in
    --print|--write|--check) ;;
    *) echo "usage: publication/inventory.sh [--check | --print | --write]" >&2; exit 2 ;;
esac
(( $# <= 1 )) || exit 2
manifest=publication/manifest.tsv
config=cmake/Larch3Production.cmake
temp=$(mktemp -d)
trap 'rm -rf -- "$temp"' EXIT
[[ -f $config && ! -L $config && ! -L cmake ]] || {
    echo "Missing production CMake source list" >&2
    exit 1
}

# The directory walk supplies an existence set. Only translation units rooted
# in the production build and their transitive local includes are selected.
find -P src include tests tools -type f -print |
    awk -v config="$config" -f publication/closure.awk > "$temp/translation"
{
    cat "$temp/translation"
    cat publication/assets.tsv
} | sort -t $'\t' -k2,2 > "$temp/manifest"

# Require portable relative paths, no links and no duplicate destinations.
awk -F '\t' '
    function safe(p) {return p ~ /^[A-Za-z0-9_][A-Za-z0-9._-]*(\/[A-Za-z0-9_][A-Za-z0-9._-]*)*$/}
    NF!=2 || !safe($1) || !safe($2) || seen[$2]++ || $1 ~ /\.py[cow]?$/ || $2 ~ /\.py[cow]?$/ {
        print "invalid or duplicate mapping: " $0 > "/dev/stderr"; exit 1
    }
' "$temp/manifest"
while IFS=$'\t' read -r source target; do
    [[ -f $source ]] || { echo "missing source: $source" >&2; exit 1; }
    part=$source
    while :; do
        [[ ! -L $part ]] || { echo "symlink in source: $part" >&2; exit 1; }
        [[ $part == */* ]] || break
        part=${part%/*}
    done
done < "$temp/manifest"

case "$mode" in
    --print) cat "$temp/manifest" ;;
    --write) install -m 644 "$temp/manifest" "$manifest" ;;
    --check)
        diff -u "$manifest" "$temp/manifest" || {
            echo 'Review the dependency changes with publication/inventory.sh --print' >&2
            exit 1
        } ;;
esac
