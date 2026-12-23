#!/usr/bin/env bash
# Standalone A25 count upper, named profiles and tariff controls for d6.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
mode=full
if [[ ${1:-} == --check ]]; then mode=frozen; shift; fi
if (( $# < 1 || $# > 2 )); then
  echo "usage: $0 [--check] OUTPUT_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
certificates=$here/../../publication/A25-B25
if [[ $mode == full ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
"${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$here/a25_marked_cover.cpp" -o "$build/cover"

# Reuse the same verified panel in all stages. The frozen path keeps
# the archive read-only, regenerating the targeted prices in scratch.
PYTHONPATH="$here${PYTHONPATH:+:$PYTHONPATH}" python3 -B - "$out" "$data" "$build" "$mode" "${A25_WORKERS:-1}" <<'PY'
from pathlib import Path
import shutil
import sys
import a25_marked as covers
import a25_marked_chain as chain
import a25_marked_check as verify
import a25_marked_faces as faces
import a25_marked_named as named
import a25_marked_prices as prices

out,data,build = map(Path,sys.argv[1:4])
engine = build/'cover'
panel = covers.Panel(data)
verify.graphs()
for mandatory in (False,True):
    for wide in (False,True):verify.tiny(engine,mandatory,wide)
if sys.argv[4]=='full':
    dest = out
    covers.acquire(panel,out,engine,int(sys.argv[5]),False)
    prices.price(panel,out)
else:
    dest = build/'review'
    dest.mkdir()
    (dest/'witness').symlink_to(out/'witness',target_is_directory=True)
    shutil.copyfile(out/'d6-rows.tsv',dest/'d6-rows.tsv')
faces.run(panel,dest)
chain.run(panel,dest)
n,obs,boxes,_,cut = named.inputs(data/'larch3-r21.e5SIe8JE',data/'larch3-A13-B13.Qmik1IPg/run/all')
named.palette(data,dest,n,obs,boxes,cut)
named.expand(data,dest,n,obs,boxes,cut)
verify.audit(dest,engine,panel)
if dest!=out:
    for receipt in dest.glob('d6-*.tsv'):
        covers.check(receipt.read_bytes()==(out/receipt.name).read_bytes(),'changed '+receipt.name)
PY
(cd "$out" && sha256sum --quiet -c "$certificates/d6-marked.sha256")
for f in "$certificates"/d6-*.tsv; do cmp "$f" "$out/${f##*/}"; done
cat "$out/d6-final.tsv"
