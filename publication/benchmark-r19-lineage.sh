#!/usr/bin/env bash
# Continue the R18 d1 opening on its own rows. No external bank or prices.
set -euo pipefail
export LC_ALL=C
r=$(realpath -e -- "${1:?R18 archive}")
bin=$(realpath -e -- "${2:?producer}")
mkdir "${3:?new output}"
root=$(realpath -e -- "$3")
parent=$r/cold/d1/solution/step-0
reader=$r/final/install/bin/larch3
source_file=$parent/source.pb
sha256sum "$bin" "$reader" "$parent"/{source.pb,proof.txt,discovery.bin} >"$root/inputs.sha256"
left=$((248000000000-37703995382))
checks=$((120000000000-1588165410))
printf 'stage\tcap\tlower\tupper\twork\tverify\tremaining\tpasses\trows\tn\td\telapsed_ns\n' >"$root/path.tsv"
stage() {
  local name=$1 units=$2 rc=0
  shift 2
  local d=$root/$name
  mkdir "$d"
  (( units <= left )) || units=$left
  local cmd=(env -i PATH=/nonexistent LC_ALL=C "$bin" certify --resume "$parent" --out "$d/run" --seconds 1560 --work "$units" --verify-work "$checks" --memory-mib 8192 --branch-percent 0 "$@")
  printf '%q ' "${cmd[@]}" >"$d/command"
  printf '\n' >>"$d/command"
  { time "${cmd[@]}" >"$d/issued.json" 2>"$d/search.log"; } 2>"$d/time" || rc=$?
  printf '%s\n' "$rc" >"$d/exit"
  [[ $rc == 0 || $rc == 3 ]] || { cat "$d/search.log"; exit 1; }
  cmp "$d/issued.json" "$d/run/RESULT.json"
  cmp "$source_file" "$d/run/source.pb"
  mkdir "$d/check"
  cp "$d/run/"{source.pb,proof.txt} "$d/check/"
  env -i PATH=/nonexistent LC_ALL=C "$reader" verify --certificate "$d/check" --seconds 300 --memory-mib 8192 --verify-work 120000000000 >"$d/replay.json"
  python3 -B - "$parent" "$d" "$units" "$left" "$checks" >>"$root/path.tsv" <<'PY'
import sys,json,hashlib
from pathlib import Path
src,d=map(Path,sys.argv[1:3])
cap,room,checks=map(int,sys.argv[3:])
a,b=[json.loads((d/f).read_bytes()) for f in ('issued.json','replay.json')]
assert a['verified'] and b['verified'] and a['work']<=cap<=room and a['verify_work']<=checks
for key in ('lower_bound','upper_bound','proof_sha256','source_sha256','observations_sha256','reference_sha256','actual_ua'):
    assert a[key]==b[key],key
assert a['prior_proof_sha256']==hashlib.sha256((src/'proof.txt').read_bytes()).hexdigest()
t=a['discovery']
print(d.name,cap,a['lower_bound'],a['upper_bound'],a['work'],a['verify_work'],room-a['work'],t['passes'],t['state_rows'],t['last_pack_n'],t['last_pack_d'],a['elapsed_ns'],sep='\t')
PY
  tail -n 1 "$root/path.tsv"
  left=$(tail -n 1 "$root/path.tsv" | cut -f7)
  checks=$((checks-$(tail -n 1 "$root/path.tsv" | cut -f6)))
  parent=$d/run
}
stage rows 110000000000 --restore rows --pilot-rounds 2
stage menu 80000000000 --portfolios
stage release 24000000000 --depth-sweeps 1 --pilot-rounds 1 --release
stage depth 44000000000 --portfolios --depth-sweeps 2
sha256sum --quiet --check "$root/inputs.sha256"
