#!/usr/bin/env bash
# Eight matched d10 continuations. The second half of a segmented
# trajectory always starts from the same first-half bytes.
set -euo pipefail
export LC_ALL=C
[[ $# == 3 ]] || { echo "usage: [CPU=0] $0 BINARY R16_ARCHIVE NEW_DIR" >&2; exit 2; }
binary=$(realpath -e "$1")
r16=$(realpath -e "$2")
seed="$r16/projections/compact-repeat-long-stagger/run"
cpu=${CPU:-0}
digest() { sha256sum "$1" | cut -d' ' -f1; }
[[ $(digest "$seed/source.pb") == 8119df47786d2768eb7de5e3050143c7f0d42d65d01a3340a751ec418658ef2e &&
   $(digest "$seed/proof.txt") == e330c1714da940474c43d1cf7e73a0048a257994181c042e6233d863657bc15b &&
   $(digest "$seed/discovery.bin") == 251af8f8c1725c4fbd3c78268528a92c05f57d1855e1eed1e8be5d553cabefb6 ]]
mkdir "$3"
out=$(realpath -e "$3")
sha256sum "$binary" "$seed"/{source.pb,proof.txt,discovery.bin} >"$out/inputs.sha256"
run() {
  local name=$1 source=$2 rounds=$3
  local dir="$out/$name" rc=0 cap=$((rounds*6000000000)) time=$((rounds*200))
  shift 3
  mkdir "$dir"
  sha256sum "$source"/{source.pb,proof.txt,discovery.bin} >"$dir/parent.sha256"
  local cmd=(taskset -c "$cpu" env PATH=/nonexistent "$binary" certify --resume "$source" --out "$dir/run"
      --work "$cap" --verify-work 120000000000 --seconds "$time" --memory-mib 4096
      --operands --stagger-widths --pilot-rounds "$rounds" "$@")
  printf '%q ' "${cmd[@]}" >"$dir/command"
  printf '\n' >>"$dir/command"
  echo "Starting $name" >&2
  "${cmd[@]}" >"$dir/result.json" 2>"$dir/log" || rc=$?
  echo "$rc" >"$dir/status"
  [[ $rc == 3 || $rc == 0 ]] || { cat "$dir/log" >&2; exit 1; }
  cmp "$dir/result.json" "$dir/run/RESULT.json"
  cmp "$dir/run/source.pb" "$source/source.pb"
  sha256sum --quiet -c "$dir/parent.sha256"
  (cd "$dir" && sha256sum command status result.json run/{proof.txt,discovery.bin,source.pb}) >"$dir/outputs.sha256"
}
run history "$seed" 8 --operand-reserve 2
run slack "$seed" 8 --operand-reserve 3
run paid "$seed" 8 --operand-reserve 1
run plain "$seed" 8
run periodic "$seed" 8 --mutation-cursor 16 --mutation-period 4
run split "$seed" 4
run carry "$out/split/run" 4 --mutation-cursor 20
run reset "$out/split/run" 4 --mutation-cursor 16
sha256sum --quiet -c "$out/inputs.sha256"
