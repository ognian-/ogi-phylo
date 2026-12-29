#!/usr/bin/env bash
# Exercise destructive cases only in throwaway repositories. The optional
# integration case clones local main with independent objects and no network.
set -euo pipefail
export LC_ALL=C GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null GIT_ALLOW_PROTOCOL=file
export GIT_AUTHOR_NAME=Fixture GIT_AUTHOR_EMAIL=fixture@example.invalid
export GIT_COMMITTER_NAME=$GIT_AUTHOR_NAME GIT_COMMITTER_EMAIL=$GIT_AUTHOR_EMAIL
unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE GIT_COMMON_DIR
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
reject() {
    if "$@" > "$tmp/refusal" 2>&1; then
        printf 'Unexpected success: %q ' "$@" >&2
        exit 1
    fi
}
case $# in
    0) public= ;;
    2) [[ $1 == --public ]] || exit 2; public=$(realpath -e -- "$2") ;;
    *) echo 'usage: publication/test.sh [--public LOCAL_CHECKOUT]' >&2; exit 2 ;;
esac
work="$tmp/private checkout"
out="$tmp/clean snapshot"
repo="$tmp/git target"
mkdir -p "$work"/{publication,cmake/public,include/larch3,src,tools,tests/topology_certify}
cp "$here"/{export.sh,closure.awk,inventory.sh,assets.tsv,retired.txt} "$work/publication/"
cd "$work"
script=$work/publication/export.sh
inventory=$work/publication/inventory.sh
while IFS=$'\t' read -r source target; do
    mkdir -p "$(dirname "$source")"
    echo "$source" > "$source"
done < publication/assets.tsv
cat > cmake/Larch3Production.cmake <<'CMAKE'
add_executable(larch3 tools/larch3_production.cpp)
add_library(production STATIC
    src/public.cpp)
foreach(component IN ITEMS one
                           two)
    add_executable(test_${component} tests/topology_certify/production_${component}.cpp)
    add_test(NAME Production_${component} COMMAND "${CMAKE_COMMAND}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/production_${component}.cmake")
endforeach()
CMAKE
printf '#include "../src/header.hpp"\n' > tools/larch3_production.cpp
printf '#include <larch3/base.hpp>\n' > src/header.hpp
cat > include/larch3/base.hpp <<'CPP'
#if !defined(LARCH3_PUBLIC_RELEASE)
#include "private.inc"
#else
#ifdef LARCH3_CHAIN_ONLY
#include "second.hpp"
#ifdef LARCH3_RESEARCH_CONTROLS
#include "not-exported.hpp"
#else
#include "production.inc"
#endif
#else
#include "private.inc"
#endif
#endif
CPP
touch include/larch3/{private.inc,production.inc}
touch src/public.cpp src/private.cpp src/unused.hpp private.py
touch tests/topology_certify/production_{one,two}.{cpp,cmake}
reject "$inventory" --write  # missing transitive header
touch include/larch3/second.hpp
"$inventory" --write
"$inventory" --check
"$script" --clean --dest "$out" > "$tmp/preview"
[[ ! -e $out ]]
mkdir "$out"
"$script" --clean --dest "$out" --apply > "$tmp/plan"
cmp "$tmp/preview" "$tmp/plan"
"$script" --check --dest "$out"
cmp "$out/README.md" README.production.md
cmp "$out/LICENSE" LICENSE
cmp "$out/THIRD_PARTY_NOTICES.md" THIRD_PARTY_NOTICES.md
[[ ! -e $out/LICENSE.research ]]
[[ -e $out/include/larch3/second.hpp && -e $out/tests/topology_certify/production_two.cmake ]]
[[ ! -e $out/src/private.cpp && ! -e $out/src/unused.hpp && ! -e $out/private.py ]]
[[ ! -e $out/include/larch3/private.inc && -f $out/include/larch3/production.inc ]]
reject "$script" --clean --dest "$out" --apply
touch "$out/unexpected"
reject "$script" --check --dest "$out"
rm "$out/unexpected"
reject "$script" --clean --dest "$work/recursive" --apply
ln -s "$out" "$tmp/link"
reject "$script" --clean --dest "$tmp/link/subdir" --apply
[[ ! -e $out/subdir ]]
mv src/header.hpp "$tmp/header"
ln -s "$tmp/header" src/header.hpp
reject "$script" --clean --dest "$tmp/new" --apply
rm src/header.hpp
mv "$tmp/header" src/header.hpp
echo '#include "unused.hpp"' >> src/public.cpp
reject "$script" --clean --dest "$tmp/new" --apply
: > src/public.cpp
cp publication/assets.tsv "$tmp/assets"
printf 'private.py\tsecret.hpp\n' >> publication/assets.tsv
reject "$inventory" --write
cp "$tmp/assets" publication/assets.tsv
for bad in '../outside' '.git/config' 'src//x' 'README.md' 'test.py'; do
    printf 'LICENSE\t%s\n' "$bad" >> publication/assets.tsv
    reject "$inventory" --write
    cp "$tmp/assets" publication/assets.tsv
done
printf '../outside\n' >> publication/retired.txt
reject "$script" --clean --dest "$tmp/new" --apply
cp "$here/retired.txt" publication/
[[ ! -e $tmp/new ]]

# Git cases use a mock reviewed commit, never the caller's checkout.
git init -q -b main "$repo"
while IFS= read -r path; do
    mkdir -p -- "$(dirname "$repo/$path")"
    echo legacy > "$repo/$path"
done < publication/retired.txt
echo previous > "$repo/README.md"
echo preserved > "$repo/unmanaged"
git -C "$repo" add .
git -C "$repo" commit -q -m initial
base=$(git -C "$repo" rev-parse HEAD)
echo "$base" > publication/upstream.commit
reject "$script" --sync --dest "$repo" --apply  # no origin/main
git -C "$repo" update-ref refs/remotes/origin/main "$base"
"$script" --sync --dest "$repo" > "$tmp/changes"
grep -q $'^M\tREADME.md$' "$tmp/changes"
grep -q $'^D\ttools/larch3_public.cpp$' "$tmp/changes"
grep -q $'^D\tLICENSE[.]research$' "$tmp/changes"
[[ $(< "$repo/README.md") == previous ]]
echo dirty > "$repo/README.md"
reject "$script" --sync --dest "$repo" --apply
[[ $(< "$repo/README.md") == dirty ]]
git -C "$repo" restore -- README.md
git -C "$repo" update-index --assume-unchanged README.md
reject "$script" --sync --dest "$repo" --apply
git -C "$repo" update-index --no-assume-unchanged README.md
git -C "$repo" commit -q --allow-empty -m advancement
new=$(git -C "$repo" rev-parse HEAD)
reject "$script" --sync --dest "$repo" --apply  # unreviewed local commit
git -C "$repo" update-ref refs/remotes/origin/main "$new"
git -C "$repo" switch -q --detach "$base"
reject "$script" --sync --dest "$repo" --apply  # unreviewed upstream
git -C "$repo" update-ref refs/remotes/origin/main "$base"
ln -s "$tmp" "$repo/include"
reject "$script" --sync --dest "$repo" --apply
rm "$repo/include"
[[ ! -e $tmp/larch3 && $(< "$repo/README.md") == previous ]]
"$script" --sync --dest "$repo" --apply > "$tmp/applied"
cmp "$tmp/changes" "$tmp/applied"
[[ $(< "$repo/unmanaged") == preserved && ! -e $repo/tools/larch3_public.cpp ]]
git -C "$repo" diff --cached --exit-code
[[ $(git -C "$repo" rev-parse HEAD) == "$base" ]]
"$script" --check --dest "$repo"
printf 'Publication fixture and safety tests passed.\n'

if [[ -n $public ]]; then
    git clone --quiet --branch main --single-branch --no-hardlinks -- "$public" "$tmp/clone"
    "$here/export.sh" --clean --dest "$tmp/standalone" --apply > "$tmp/clean-actions"
    "$here/export.sh" --sync --dest "$tmp/clone" --dry-run > "$tmp/sync-preview"
    "$here/export.sh" --sync --dest "$tmp/clone" --apply > "$tmp/sync-actions"
    cmp "$tmp/sync-preview" "$tmp/sync-actions"
    diff -qr --exclude=.git "$tmp/standalone" "$tmp/clone"
    printf 'Standalone files and synchronized main agree.\n'
fi
