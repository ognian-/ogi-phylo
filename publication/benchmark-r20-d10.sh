#!/usr/bin/env bash
# One d10 continuation. Caller supplies remaining work and wall caps.
set -euo pipefail
export LC_ALL=C
[[ $# -ge 8 ]] || { echo "usage: $0 PRODUCER CHECKER SEED OUTPUT CPU WORK SECONDS RESTORE [OPTIONS...]" >&2; exit 2; }
binary=$(realpath -e "$1")
checker=$(realpath -e "$2")
seed=$(realpath -e "$3")
mkdir "$4"
out=$(realpath -e "$4")
cpu=$5
work=$6
seconds=$7
share=$8
shift 8
inputs=("$binary" "$checker" "$seed"/{source.pb,proof.txt})
if [[ $share == proof ]]; then
  restore=(--restore proof)
else
  restore=(--restore-percent "$share")
  inputs+=("$seed/discovery.bin")
fi
sha256sum "${inputs[@]}" >"$out/inputs.sha256"
common=(taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C)
limits=(--verify-work "${VERIFY_WORK:-115000000000}" --memory-mib 8192)
produce=("${common[@]}" "$binary" certify --resume "$seed" --out "$out/run"
    --operands --stagger-widths --pilot-rounds "${ROUNDS:-64}" --branch-percent 0 "${restore[@]}"
    --work "$work" --seconds "$seconds" "${limits[@]}" "$@")
printf '%q ' "${produce[@]}" >"$out/command"
printf '\n' >>"$out/command"
rc=0
"${produce[@]}" >"$out/result.json" 2>"$out/log" || rc=$?
echo "$rc" >"$out/status"
[[ $rc == 3 || $rc == 0 ]] || { cat "$out/log" >&2; exit 1; }
cmp "$out/result.json" "$out/run/RESULT.json"
cmp "$out/run/source.pb" "$seed/source.pb"
mkdir "$out/replay"
cp "$out/run"/{proof.txt,source.pb} "$out/replay/"
check=("${common[@]}" "$checker" verify --certificate "$out/replay" --seconds 600 "${limits[@]}")
printf '%q ' "${check[@]}" >"$out/replay-command"
printf '\n' >>"$out/replay-command"
"${check[@]}" >"$out/replayed.json" 2>"$out/replayed.log"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && sha256sum command status result.json replay-command replayed.json run/{proof.txt,source.pb}
 if [[ -f run/discovery.bin ]]; then sha256sum run/discovery.bin; fi) >"$out/outputs.sha256"
