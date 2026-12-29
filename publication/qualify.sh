#!/usr/bin/env bash
# Build, test and install a standalone export. No Python or research include
# paths should be necessary, including while exercising the installed CLI.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
root=$(dirname -- "$here")
die() { echo "qualify: $*" >&2; exit 1; }
usage() {
    cat <<'HELP'
Usage: publication/qualify.sh SNAPSHOT --build NEW_DIR [--compiler GXX] [--jobs N]
       [--fetch | --prefix 'OGI_PREFIX;CKIT_PREFIX' | --libogi SOURCE --ckit SOURCE]
The default tries installed packages first and may fetch the pinned versions.
HELP
}
if [[ ${1:-} == --help ]]; then usage; exit 0; fi
(( $# >= 3 )) || { usage >&2; exit 2; }
src=$(realpath -e -- "$1")
shift
work= compiler=${CXX:-c++} jobs=${CMAKE_BUILD_PARALLEL_LEVEL:-2}
prefix= libogi= ckit= fetch=AUTO
while (( $# )); do
    case "$1" in
        --build) work=${2:?missing build directory}; shift ;;
        --compiler) compiler=${2:?missing compiler}; shift ;;
        --jobs) jobs=${2:?missing job count}; shift ;;
        --prefix) prefix=${2:?missing prefix}; shift ;;
        --libogi) libogi=$(realpath -e -- "${2:?missing libogi}"); shift ;;
        --ckit) ckit=$(realpath -e -- "${2:?missing Ckit}"); shift ;;
        --fetch) fetch=ON ;;
        *) usage >&2; exit 2 ;;
    esac
    shift
done
[[ $jobs =~ ^[1-9][0-9]*$ ]] || die 'expected a positive job count'
[[ -n $work ]] || die 'expected --build NEW_DIR'
[[ $(realpath -m -- "$work") == "$(realpath -ms -- "$work")" ]] || die 'symlink in build path'
work=$(realpath -m -- "$work")
[[ ! -e $work && ! -L $work && $work != "$src"/* && $work != "$root"/* ]] ||
    die 'choose a new build directory outside the exported and research sources'
[[ -z $libogi && -z $ckit || -n $libogi && -n $ckit ]] || die 'specify both dependency sources'
[[ -z $libogi || -z $prefix ]] || die 'select installed packages or source checkouts'
[[ $fetch != ON || -z $libogi$prefix ]] || die '--fetch conflicts with local dependencies'
compiler=$(command -v -- "$compiler") || die 'C++ compiler not found'
readelf=$(command -v readelf || command -v llvm-readelf) || die 'readelf not found'
args=()
if [[ -n $prefix ]]; then
    fetch=OFF
    args+=("-DCMAKE_PREFIX_PATH=$prefix")
elif [[ -n $libogi ]]; then
    fetch=OFF
    args+=("-DLARCH3_LIBOGI_SOURCE=$libogi" "-DLARCH3_CKIT_SOURCE=$ckit")
fi

"$here/export.sh" --check --dest "$src"
mkdir -- "$work"
build=$work/build
prefix=$work/install
export CMAKE_BUILD_PARALLEL_LEVEL=$jobs
export GIT_TERMINAL_PROMPT=0
# Keep the qualification evidence beside the build, outside the export.
(
    cd "$src"
    cut -f2 "$here/manifest.tsv" | xargs sha256sum --
) > "$work/sources.sha256"
{
    cmake --version
    ninja --version
    "$compiler" --version
    cat "$here/upstream.commit"
    sha256sum "$here"/{manifest.tsv,retired.txt}
} > "$work/toolchain.txt"

cmake -S "$src" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_CXX_COMPILER=$compiler" "-DCMAKE_INSTALL_PREFIX=$prefix" \
    "-DLARCH3_FETCH_CKIT=$fetch" -DBUILD_TESTING=ON \
    -DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE "${args[@]}" 2>&1 | tee "$work/configure.log"
cmake --build "$build" --parallel "$jobs" 2>&1 | tee "$work/build.log"
ctest --test-dir "$build" -j 1 --output-on-failure --no-tests=error 2>&1 | tee "$work/test.log"
cmake --install "$build" 2>&1 | tee "$work/install.log"

inner=$build
if [[ -f $build/_build/build.ninja ]]; then inner=$build/_build; fi
ninja -C "$inner" -t deps > "$work/deps.txt"
[[ -s $inner/compile_commands.json && -s $work/deps.txt ]] || die 'missing compiler or dependency records'
if grep -F -- "$root/" "$inner/compile_commands.json" "$work/deps.txt"; then
    die 'standalone build reached the research checkout'
fi
# Check the private scanner against the files actually used by GCC. Ninja
# includes each translation unit as a dependency alongside its headers.
awk -v base="    $src/" 'index($0,base)==1 {print substr($0,5)}' "$work/deps.txt" |
    xargs -r -d '\n' realpath --relative-to="$src" -- |
    sort -u > "$work/compiled.txt"
awk -F '\t' '$2 ~ /\.(cpp|hpp|inc|h)$/ { print $2 }' "$here/manifest.tsv" > "$work/expected.txt"
diff -u "$work/expected.txt" "$work/compiled.txt" || die 'native dependency set differs from export'
bin=$prefix/bin/larch3
cmake "-DREADELF=$readelf" "-DBINARY=$bin" -P "$src/cmake/CheckPublicLarch3.cmake"
"$readelf" -W -d "$bin" > "$work/elf.txt"
cmp "$src/LICENSE" "$prefix/share/larch3/LICENSE"
cmp "$src/THIRD_PARTY_NOTICES.md" "$prefix/share/larch3/THIRD_PARTY_NOTICES.md"
[[ ! -e $prefix/share/larch3/LICENSE.research ]] || die 'obsolete project license installed'
cmp "$src/README.md" "$prefix/share/doc/Larch3/README.md"
if [[ -n $(find "$prefix" -iname '*.py*' -print -quit) ]]; then die 'unexpected Python payload'; fi
"$bin" --help > "$work/help.txt"
for command in optimize certify verify solve; do
    "$bin" "$command" --help > "$work/$command-help.txt"
    [[ -s $work/$command-help.txt ]] || die "empty $command help"
done
if grep -Eq '(^[[:space:]]*refit[[:space:]]|--(joint|founders|compact|portfolios|branch-bank|probe|edited-partners|compare-splits|paid-projections|leaf-operands))' "$work/"*help.txt; then
    die 'experimental control in installed help'
fi
for command in 'refit --help' 'verify --joint .' 'certify --compact' 'optimize --founders'; do
    read -ra args <<< "$command"
    status=0
    "$bin" "${args[@]}" >/dev/null 2>&1 || status=$?
    [[ $status == 2 ]] || die "unexpected installed command status $command = $status"
done
printf 'help;\ntopology_certify(S, 100000000, 67108864);\n' > "$work/check.l3"
"$bin" --script-mode submission --check --script "$work/check.l3"
cmake "-DLARCH3=$bin" "-DTEST_DIR=$work/installed-smoke" -P "$src/tests/topology_certify/public_cli.cmake"
(cd "$src" && sha256sum --quiet --check "$work/sources.sha256")
sha256sum "$bin" "$work/sources.sha256" | tee "$work/qualified.sha256"
