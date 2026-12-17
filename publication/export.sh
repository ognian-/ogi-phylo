#!/usr/bin/env bash
# The research checkout supplies reviewed files. No Git index, ref or remote
# is changed. Nothing is written to the destination without --apply.
set -euo pipefail
export LC_ALL=C GIT_OPTIONAL_LOCKS=0 GIT_NO_REPLACE_OBJECTS=1
unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE GIT_COMMON_DIR
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
root=$(dirname -- "$here")
die() { echo "export: $*" >&2; exit 1; }
usage() {
    echo 'Usage: publication/export.sh (--clean | --sync | --check) --dest DIR [--dry-run | --apply]'
}
mode= action= dest=
while (( $# )); do
    case "$1" in
        --clean|--sync|--check) [[ -z $mode ]] || die 'select one mode'; mode=$1 ;;
        --apply|--dry-run) [[ -z $action ]] || die 'select one action'; action=$1 ;;
        --dest) [[ -z $dest && $# -ge 2 && -n $2 ]] || die 'expected one destination'; dest=$2; shift ;;
        --help|-h) usage; exit 0 ;;
        *) usage >&2; exit 2 ;;
    esac
    shift
done
[[ -n $mode && -n $dest ]] || { usage >&2; exit 2; }
[[ $mode != --check || -z $action ]] || die '--check takes no action flag'
action=${action:---dry-run}
canonical=$(realpath -m -- "$dest")
[[ $canonical == "$(realpath -ms -- "$dest")" ]] || die "symlink in destination: $dest"
dest=$canonical
[[ $dest != / && $dest != "$root" && $dest != "$root"/* && $root != "$dest"/* ]] ||
    die 'choose a destination outside the research checkout'
parent=$(dirname -- "$dest")
[[ -d $parent ]] || die "missing destination parent: $parent"
cd "$root"
"$here/inventory.sh" --check
manifest=$here/manifest.tsv
retired=$here/retired.txt
# Retirement is explicit even when a file disappears from the current set.
awk -F '\t' '
    NR==FNR {active[$2] = 1; next}
    NF!=1 || $1 !~ /^[A-Za-z0-9_][A-Za-z0-9._-]*(\/[A-Za-z0-9_][A-Za-z0-9._-]*)*$/ ||
    ($1 in active) || seen[$1]++ {print "unsafe retirement: " $0 > "/dev/stderr"; exit 1}
' "$manifest" "$retired"

# All destinations are regular, non-executable files. Walk every parent even
# for a new target so that an existing directory link cannot redirect a write.
plain_path() {
    local path=$1
    [[ ! -e $dest/$path || -f $dest/$path ]] || die "unexpected target type: $path"
    while :; do
        [[ ! -L $dest/$path ]] || die "linked destination: $path"
        [[ $path == */* ]] || break
        path=${path%/*}
        [[ ! -e $dest/$path || -d $dest/$path ]] || die "non-directory parent: $path"
    done
}

guard() {
    local base head tip status flags
    if [[ $mode == --clean ]]; then
        if [[ -e $dest ]]; then
            [[ -d $dest && -z $(find "$dest" -mindepth 1 -print -quit) ]] ||
                die 'clean export needs an absent or empty destination'
        fi
        return
    fi
    [[ -d $dest ]] || die 'missing checkout or snapshot'
    [[ $mode == --sync ]] || return 0
    [[ ! -L $dest/.git && $(git -C "$dest" rev-parse --show-toplevel) == "$dest" ]] ||
        die 'sync needs the root of a Git checkout'
    base=$(< "$here/upstream.commit")
    [[ $base =~ ^[0-9a-f]{40}$ ]] || die 'bad reviewed upstream commit'
    tip=$(git -C "$dest" rev-parse --verify 'refs/remotes/origin/main^{commit}') ||
        die 'missing origin/main, fetch and review upstream first'
    head=$(git -C "$dest" rev-parse --verify HEAD)
    [[ $tip == "$base" && $head == "$base" ]] ||
        die "review upstream changes first (expected $base, origin/main $tip, HEAD $head)"
    status=$(git -C "$dest" status --porcelain --untracked-files=all --ignored=matching)
    [[ -z $status ]] || die 'sync requires a clean checkout, including ignored files'
    flags=$(git -C "$dest" ls-files -v | sed -n '/^H /!p')
    [[ -z $flags ]] || die 'sparse or assume-unchanged paths in checkout'
}

guard
declare -a adds=() changes=() removals=()
declare -A inputs=()
while IFS=$'\t' read -r src path; do
    inputs[$path]=$src
    plain_path "$path"
    if [[ ! -f $dest/$path ]]; then
        adds+=("$path")
    elif [[ -x $dest/$path ]] || ! cmp -s -- "$src" "$dest/$path"; then
        changes+=("$path")
    fi
done < "$manifest"
while IFS= read -r path; do
    plain_path "$path"
    if [[ -e $dest/$path ]]; then
        if [[ $mode == --sync ]]; then
            git -C "$dest" ls-files --error-unmatch -- "$path" >/dev/null ||
                die "untracked retirement: $path"
        fi
        removals+=("$path")
    fi
done < "$retired"
for path in "${adds[@]}"; do printf 'A\t%s\n' "$path"; done
for path in "${changes[@]}"; do printf 'M\t%s\n' "$path"; done
for path in "${removals[@]}"; do printf 'D\t%s\n' "$path"; done
printf '%s %s  add %d  modify %d  retire %d\n' "$mode" "$dest" \
    "${#adds[@]}" "${#changes[@]}" "${#removals[@]}" >&2
if [[ $mode == --check ]]; then
    (( ${#adds[@]} + ${#changes[@]} + ${#removals[@]} == 0 )) ||
        die 'snapshot differs from the publication manifest'
    if [[ -e $dest/.git || -L $dest/.git ]]; then
        [[ ! -L $dest/.git && $(git -C "$dest" rev-parse --show-toplevel) == "$dest" ]] ||
            die 'invalid checkout marker'
    else
        diff -u <(cut -f2 "$manifest") <(cd "$dest" && find . ! -type d -printf '%P\n' | sort) ||
            die 'extra files in clean snapshot'
    fi
    exit 0
fi
if [[ $action != --apply ]]; then
    echo 'dry run, destination unchanged' >&2
    exit 0
fi

stage=$(mktemp -d -- "$parent/.larch3-stage.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
mkdir "$stage/files"
for path in "${adds[@]}" "${changes[@]}"; do
    install -Dm644 -- "${inputs[$path]}" "$stage/files/$path"
done
# Finish all copies and check the guard again before the first destination edit.
guard
if [[ $mode == --clean ]]; then
    mv -T -- "$stage/files" "$dest"
else
    for path in "${adds[@]}" "${changes[@]}"; do
        plain_path "$path"
        mkdir -p -- "$(dirname -- "$dest/$path")"
        mv -T -- "$stage/files/$path" "$dest/$path"
    done
    for path in "${removals[@]}"; do
        plain_path "$path"
        rm -- "$dest/$path"
    done
fi
"$here/export.sh" --check --dest "$dest"
