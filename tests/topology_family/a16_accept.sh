#!/usr/bin/env bash
# Run after t16_founder_starts.py. Optional EXPANSION_DIR points to the
# native A16 expansion run containing all/ and seven/.
set -euo pipefail
export LC_ALL=C
if (( $# < 4 || $# > 5 )); then
  echo "usage: $0 TOOL RESULTS_ROOT FRESH_FOUNDERS NEW_DIR [EXPANSION_DIR]" >&2
  exit 2
fi
tool=$(realpath -e "$1")
results=$(realpath -e "$2")
fresh=$(realpath -e "$3")
work=$(realpath -m "$4")
mkdir "$work"
here=tests/topology_family
python3 -B "$here/a16_accept.py" "$tool" "$results" "$work/nested"
python3 -B "$here/a16_accept_panels.py" "$tool" "$results" "$fresh" "$work/donors"
panel=$work/donors/second-4096
if (( $# == 5 )); then
  for f in wave-1.tsv splice.tsv reprice.tsv witness.pb reprice.pb; do
    cmp "$panel/$f" "$5/all/$f"
  done
fi
python3 -B "$here/a16_accept_second.py" "$results" "$panel" "$work/second" &
second=$!
python3 -B "$here/a16_accept_analysis.py" "$results" "$panel" "$work/analysis" &
analysis=$!
python3 -B "$here/a16_accept_donors.py" "$results" "$work/donors" "$work/verified"
python3 -B "$here/a16_accept_pairs.py" "$tool" "$results" "$work/donors" "$work/verified" "$work/pairs"
wait "$second"
wait "$analysis"
if [[ ${A16_REPEAT:-0} == 1 ]]; then
  python3 -B "$here/a16_accept_repeat.py" "$results" "$work/repeat"
  list=$work/donors/fresh-all.list
  flags=(--source "$(head -1 "$list")" --founders "$list" --memory-mib 3072 --work 80000000000
         --seconds 600 --iterations 2)
  "$tool" symbolic-topologies "${flags[@]}" --out "$work/fresh-iterated" >"$work/fresh-produce.json"
  "$tool" verify-symbolic "${flags[@]}" --result "$work/fresh-iterated" >"$work/fresh-verify.json"
fi
