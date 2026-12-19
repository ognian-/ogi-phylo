#!/usr/bin/env bash
# Paired continuation of the R17 cold d10 trajectory.
set -euo pipefail
export LC_ALL=C
[[ $# == 3 ]] || { echo "usage: [CPU=2] $0 BINARY R17_ARCHIVE NEW_DIR" >&2; exit 2; }
binary=$(realpath -e "$1")
r17=$(realpath -e "$2")
seed="$r17/extend-d10/1/run"
verifier="$r17/pinned/larch3"
cpu=${CPU:-2}
digest() { sha256sum "$1" | cut -d' ' -f1; }
[[ $(digest "$seed/source.pb") == 660fbf035ced3cd39d7591e670238a59fd25236217a2cb8da5a2f3c3291260dc &&
   $(digest "$seed/proof.txt") == fa65f1c456ae452609d7a474a08d2c52ddf104e8646e88296b4600ba23064ab4 &&
   $(digest "$seed/discovery.bin") == 3c76a8f558a11da242a66fdd195cd950e1ef8158133f84d61a0ff5f6148ac0be &&
   $(digest "$verifier") == 834cbc109c90abe8e99e21b24805c72dbb537490ddf7b37c6371e4a8fc22290b ]]
mkdir "$3"
out=$(realpath -e "$3")
sha256sum "$binary" "$verifier" "$seed"/{source.pb,proof.txt,discovery.bin} >"$out/inputs.sha256"
run() {
  local name=$1 dir="$out/$1" rc=0
  shift
  mkdir "$dir"
  local cmd=(taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "$binary" certify --resume "$seed" --out "$dir/run"
      --operands --stagger-widths --pilot-rounds 16 --branch-percent 0
      --work 48000000000 --verify-work 120000000000 --seconds 1200 --memory-mib 8192 "$@")
  printf '%q ' "${cmd[@]}" >"$dir/command"
  printf '\n' >>"$dir/command"
  echo "Starting $name" >&2
  "${cmd[@]}" >"$dir/result.json" 2>"$dir/log" || rc=$?
  echo "$rc" >"$dir/status"
  [[ $rc == 3 || $rc == 0 ]] || { cat "$dir/log" >&2; exit 1; }
  cmp "$dir/result.json" "$dir/run/RESULT.json"
  cmp "$dir/run/source.pb" "$seed/source.pb"
  mkdir "$dir/replay"
  cp "$dir/run"/{proof.txt,source.pb} "$dir/replay/"
  (cd "$dir/replay" && taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "$verifier" verify \
      --source source.pb --proof proof.txt --verify-work 120000000000 --seconds 600 --memory-mib 8192) \
      >"$dir/replayed.json" 2>"$dir/replayed.log"
  sha256sum --quiet -c "$out/inputs.sha256"
  (cd "$dir" && sha256sum command status result.json replayed.json run/{proof.txt,discovery.bin,source.pb}) >"$dir/outputs.sha256"
}
run bundle --bundle-slots 384
run ordinary
