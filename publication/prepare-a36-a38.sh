#!/usr/bin/env bash
# Rebuild the historical research binary and the d2 link inputs in scratch.
# The optional second argument is a wheel directory or a local pip download cache.
set -euo pipefail
umask 077
if (( $# < 1 || $# > 2 )); then
    echo "usage: $0 NEW_DIRECTORY [LOCAL_WHEELS]" >&2
    exit 2
fi
root=$(dirname "$(dirname "$(realpath "$0")")")
py=${PYTHON:-python3}
revision=a98ee4ffc142fbd69b89fae224101a22b3134070
pin=3b52cdfbfa4010b24332b7c12dcfd56b17521935bb4b039b17fe0b48a50df0c9
compiler=${LARCH3_CXX:-$HOME/install/gcc-trunk/bin/g++-trunk}
git -C "$root" cat-file -e "$revision^{commit}"
mkdir -- "$1"
out=$(realpath -e -- "$1")
if (( $# == 2 )); then
    "$py" -B - "$2" "$out/python" <<'PY'
from hashlib import sha256
from pathlib import Path
import sys
import zipfile

source, dest = map(Path, sys.argv[1:])
# Original CPython 3.14 musllinux x86-64 wheels. A pip cache can store
# them without a .whl suffix. Only unpack an exact byte match.
pins = {
    17079719: ('numpy-2.5.5', 'e10e81d1db6c8fa507f61bebfd1ea383971dbc40c2005ed4db88fac5538b1ef6'),
    37469416: ('scipy-1.18.1', '95298364e251be3e60249facbeeca03631d3bb7584f85879516ec55ac717b81f'),
    4325777: ('highspy-1.16.1', 'd612398530c4988db65d62587fc80a574afad521fefd7816dbfd1dd91252fd39'),
}
if sys.implementation.cache_tag != 'cpython-314':
    sys.exit('Cached wheels need CPython 3.14. For an installed environment omit LOCAL_WHEELS.')
if not source.is_dir():
    sys.exit(f'Missing wheel directory {source}')
for p in source.rglob('*'):
    if p.suffix not in ('.body', '.whl') or not p.is_file():
        continue
    size = p.stat().st_size
    if size in pins and sha256(p.read_bytes()).hexdigest() == pins[size][1]:
        with zipfile.ZipFile(p) as wheel:
            wheel.extractall(dest)
        print('Restored', pins.pop(size)[0])
    if not pins:
        break
if pins:
    sys.exit('Missing pinned local wheels for ' + ', '.join(name for name, _ in pins.values()))
PY
    export PYTHONPATH="$out/python"
fi
"$py" -B -c 'import numpy, scipy.optimize, highspy; print(numpy.__version__, scipy.__version__, highspy.Highs().version())'
extract() {
    mkdir "$out/$3"
    git -C "$1" archive "$2" | tar -xf - -C "$out/$3"
}
# Keep dependency source and generated headers available for the d2 link.
# Explicit source paths allow the same build from unpacked source trees.
ckit=${LARCH3_CKIT_SOURCE:-}
ogi=${LARCH3_LIBOGI_SOURCE:-}
if [[ -z $ckit ]]; then
    extract "$root/../ckit" 6b771e9a2e5642a24ac8710c9bbf89f9e2878947 ckit
    ckit=$out/ckit
fi
if [[ -z $ogi ]]; then
    extract "$root/../libogi" 8a20a146712c99a60337da7b3dc95ecec777d3c2 libogi
    ogi=$out/libogi
fi
ckit=$(realpath -e -- "$ckit")
ogi=$(realpath -e -- "$ogi")
extract "$root" "$revision" source
cmake -S "$out/source" -B "$out/build" -G Ninja \
    -DCMAKE_CXX_COMPILER="$compiler" -DCMAKE_BUILD_TYPE=Release \
    -DLARCH3_PRODUCTION=ON -DLARCH3_RESEARCH_CONTROLS=ON -DBUILD_TESTING=ON \
    -DLARCH3_CKIT_SOURCE="$ckit" \
    -DLARCH3_LIBOGI_SOURCE="$ogi"
cmake --build "$out/build" --target larch3 --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"
(cd "$out/build" && printf '%s  larch3\n' "$pin" | sha256sum -c -)
{
    printf 'export PYTHON=%q\n' "$("$py" -B -c 'import sys; print(sys.executable)')"
    if (( $# == 2 )); then printf 'export PYTHONPATH=%q\n' "$out/python"; fi
    printf 'export LARCH3_CAMPAIGN_TOOL=%q\n' "$out/build/larch3"
} >"$out/environment.sh"
printf 'Use this build in Bash with\nsource %q\n' "$out/environment.sh"
