#!/usr/bin/env bash
# Exercise failed replay on changed records without altering the input.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
if (( $# != 2 )); then
  echo "usage: $0 TOOL D2_BLOCK_RESULTS" >&2
  exit 2
fi
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
opts=(--blocks --local-focus 107 --priority 313/1,433/4)
cp -R -- "$2" "$tmp/check"
for target in block-counterexamples.tsv regional-rules.tsv; do
  printf '0\n' >> "$tmp/check/$target"
  if "$here/a14_case.sh" "$1" d2 verify "$tmp/check" "${opts[@]}" >"$tmp/stdout" 2>"$tmp/stderr"; then
    echo "accepted forged $target" >&2
    exit 1
  fi
  grep -q 'canonical replay differs' "$tmp/stderr"
  cp -- "$2/$target" "$tmp/check/$target"
done
if A14_WORK=100000000 "$here/a14_case.sh" "$1" d2 produce "$tmp/stop" "${opts[@]}" >"$tmp/stdout" 2>"$tmp/stderr"; then
  echo 'ignored work cap' >&2
  exit 1
fi
test ! -e "$tmp/stop"
echo "Block mutations and work cap checked"
