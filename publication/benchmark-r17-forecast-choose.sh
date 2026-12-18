#!/usr/bin/env bash
# No target or target digest in the planning process.
set -euo pipefail
export LC_ALL=C
(( $# >= 3 )) || { echo 'usage: choose BINARY NEW_DIR PREFIX...' >&2; exit 1; }
bin=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
mkdir -- "$2"
o=$(realpath -e -- "$2")
shift 2
fields(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
sha(){ sha256sum <"$1"|cut -d' ' -f1; }
sha256sum -- "$bin" "$here"/benchmark-r17-forecast{.cpp,-rules.md,-plan.md,-choose.sh} \
    "$here"/benchmark-r15-forecast{.cpp,-cover.hpp} >"$o/prefix.sha256"
paths=()
prev=
for slot;do
   p=$(realpath -e -- "$slot")
   f=$p/discovery.bin
   [[ $(head -c8 "$f") =~ ^L3DISC0[12]$ ]]
   [[ $(head -c-32 "$f" |sha256sum|cut -d' ' -f1) == "$(tail -c32 "$f"|od -An -v -tx1|tr -d ' \n')" ]]
   [[ $(fields "$p/RESULT.json" 'verified upper_bound proof_sha256 source_sha256') == \
       "$(printf 'true\t629\t%s\t%s' "$(sha "$p/proof.txt")" "$(sha "$p/source.pb")")" ]]
   if [[ -n $prev ]];then
      cmp "$prev/source.pb" "$p/source.pb"
      [[ $(fields "$p/RESULT.json" 'prior_proof_sha256') == "$(sha "$prev/proof.txt")" ]]
   fi
   sha256sum -- "$p"/{proof.txt,source.pb,RESULT.json,discovery.bin} >>"$o/prefix.sha256"
   paths+=("$p")
   prev=$p
done
cd -- "$o"
printf '%s\n' "${paths[@]}" >prefix.txt
"$bin" plan "${paths[@]}" >features.tsv
sha256sum --quiet -c prefix.sha256
sha256sum -- *.tsv prefix.txt prefix.sha256 >frozen.sha256
date -u >frozen.utc
