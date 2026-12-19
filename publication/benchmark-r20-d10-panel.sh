#!/usr/bin/env bash
# One continuation from a frozen R19 checkpoint. A fresh directory is required.
set -euo pipefail
export LC_ALL=C
[[ $# == 7 ]] || { echo "usage: $0 R18 R19 BINARY DIR CPU ARM DRIVER" >&2; exit 2; }
r18=$(realpath -e "$1")
r19=$(realpath -e "$2")
r20=$(realpath -e "$3")
root=$(realpath -e "$4")
cpu=$5
arm=$6
driver=$(realpath -e "$7")
old="$r19/final/install/bin/larch3"
producer="$r20"
checker="$old"
case "$arm" in
  ordinary|edited|baseline) producer="$old"; checker="$r18/final/install/bin/larch3" ;;
esac
out="$root/$arm"
restore=50
case "$arm" in
  ordinary|edited|leaf-tail)
    seed="$r19/cold/d10/solution/certificate"
    bank=92a30a1de0a87d1b8906e900c544fc034fcaffafba162788127468d726f50d3b
    proof=0cbe6d5e868f5642e830df29e434f4f95a2f5210894a4760a43f17bdfeab55f9
    grant=42000000000
    seconds=1400
    export ROUNDS=64
    opts=(--refresh-challengers)
    if [[ "$arm" != ordinary ]]; then
      opts=(--bundle-slots 384 --edited-partners --refresh-challengers --mutation-cursor 64)
    fi
    if [[ "$arm" == leaf-tail ]]; then opts+=(--leaf-operands); fi
    ;;
  baseline|wide|contact|pivot|compact|deletions)
    seed="$r19/cold/d10/solution/step-9"
    bank=3c76a8f558a11da242a66fdd195cd950e1ef8158133f84d61a0ff5f6148ac0be
    proof=eb20722d6b0af20f40705e6e141cf92d65b5bf1d474530dd22a8374e7998066d
    grant=64000000000
    seconds=1100
    export ROUNDS=32
    opts=(--bundle-slots 384 --edited-partners --refresh-challengers)
    if [[ "$arm" != baseline ]]; then opts+=(--wide-edits); fi
    ;;
  wide-follow|contact-follow|pivot-follow)
    prior="$root/${arm%-follow}"
    seed="$prior/run"
    (cd "$prior" && sha256sum --quiet -c outputs.sha256)
    proof=$(sha256sum "$seed/proof.txt" | cut -d' ' -f1)
    bank=$(sha256sum "$seed/discovery.bin" | cut -d' ' -f1)
    # Subtract the more expensive of the two frozen R19 prefixes.
    read -r grant seconds < <(python3 - "$prior/result.json" <<'PY'
import json, sys
r = json.load(open(sys.argv[1]))
assert r['verified'] and r['work'] <= 64_000_000_000
print(190_000_000_000 - r['work'],
      (3_000_000_000_000 - 772_376_323_922 - r['elapsed_ns']) // 10**9)
PY
    )
    export ROUNDS=64
    opts=(--bundle-slots 384 --edited-partners --refresh-challengers --wide-edits)
    ;;
  pivot-fixed|pivot-heavy|pivot-public|pivot-public2)
    previous=(pivot pivot-follow)
    if [[ "$arm" == pivot-public2 ]]; then previous+=(pivot-public); fi
    results=()
    for name in "${previous[@]}"; do
      prior="$root/$name"
      (cd "$prior" && sha256sum --quiet -c outputs.sha256)
      results+=("$prior/result.json")
    done
    seed="$prior/run"
    proof=$(sha256sum "$seed/proof.txt" | cut -d' ' -f1)
    bank=$(sha256sum "$seed/discovery.bin" | cut -d' ' -f1)
    read -r grant seconds version restore < <(python3 - "$arm" "${results[@]}" <<'PY2'
import json, sys
prior = [json.load(open(name)) for name in sys.argv[2:]]
assert all(r['verified'] for r in prior)
assert prior[0]['work'] + prior[1]['work'] <= 190_000_000_000
fixed = sys.argv[1] in ('pivot-fixed', 'pivot-heavy')
available = (190_000_000_000 if fixed else 1_040_000_000_000 - 169_001_556_406) - sum(r['work'] for r in prior)
remaining = (3_000_000_000_000 if fixed else 3_900_000_000_000) - 772_376_323_922 - sum(r['elapsed_ns'] for r in prior)
assert available > 0 and remaining >= 1_000_000_000
# The later public calls follow the controller's expanded load share
# and scale their grant from the previous call's measured restore.
load = min(80_000_000_000, prior[-1]['discovery']['restore_work'])
grant = min(max(160_000_000_000, 4*load), available)
heavy = sys.argv[1] == 'pivot-heavy' or len(prior) >= 3
print(grant, remaining // 10**9, prior[-1]['proof_version'], 75 if heavy else 50)
PY2
    )
    export ROUNDS=64 VERIFY_WORK=100000000000
    opts=(--bundle-slots 384 --edited-partners --refresh-challengers --wide-edits)
    if [[ "$version" == 6 ]]; then opts+=(--leaf-operands); fi
    ;;
  *) exit 2 ;;
esac
[[ $(sha256sum "$seed/discovery.bin"|cut -d' ' -f1) == "$bank" &&
   $(sha256sum "$seed/proof.txt"|cut -d' ' -f1) == "$proof" &&
   $(sha256sum "$seed/source.pb"|cut -d' ' -f1) == 660fbf035ced3cd39d7591e670238a59fd25236217a2cb8da5a2f3c3291260dc ]]
"$driver" "$producer" "$checker" "$seed" "$out" "$cpu" "$grant" "$seconds" "$restore" "${opts[@]}"
