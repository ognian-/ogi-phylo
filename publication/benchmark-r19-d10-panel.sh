#!/usr/bin/env bash
# Run one matched path. Keep cold qualification separate.
set -euo pipefail
export LC_ALL=C
[[ $# == 7 ]] || { echo "usage: $0 R17 R18 R19_BINARY DIR CPU ARM DRIVER" >&2; exit 2; }
r17=$(realpath -e "$1")
r18=$(realpath -e "$2")
r19=$(realpath -e "$3")
root=$(realpath -e "$4")
cpu=$5
arm=$6
run=$(realpath -e "$7")
out="$root/$arm"
mkdir "$out"
seed="$r18/cold/d10/solution/step-9"
frozen="$r18/final/install/bin/larch3"
prior="$r17/pinned/larch3"
pin() {
  [[ $(sha256sum "$seed/discovery.bin"|cut -d' ' -f1) == "$1" &&
     $(sha256sum "$seed/proof.txt"|cut -d' ' -f1) == "$2" &&
     $(sha256sum "$seed/source.pb"|cut -d' ' -f1) == 660fbf035ced3cd39d7591e670238a59fd25236217a2cb8da5a2f3c3291260dc ]]
}
case $arm in
  ordinary|bundle|compact|edited|refresh|rebuilt)
    pin 3c76a8f558a11da242a66fdd195cd950e1ef8158133f84d61a0ff5f6148ac0be 74af71d25bc0284dfe59ff0de05cdc52e09b80b5c7bf7053fa058270da4c8832
    producer="$frozen"
    checker="$prior"
    opts=()
    follow=()
    if [[ $arm != ordinary ]]; then opts=(--bundle-slots 384); fi
    if [[ $arm == edited || $arm == refresh || $arm == rebuilt || $arm == compact ]]; then
      producer="$r19"
      checker="$frozen"
      if [[ $arm != compact ]]; then opts+=(--edited-partners); fi
      if [[ $arm == refresh || $arm == rebuilt ]]; then
        opts+=(--refresh-challengers)
        follow+=(--refresh-challengers)
      fi
    fi
    "$run" "$producer" "$checker" "$seed" "$out/a" "$cpu" 48000000000 1200 50 "${opts[@]}"
    "$run" "$producer" "$checker" "$out/a/run" "$out/b" "$cpu" 48000000000 1200 50 "${follow[@]}"
    ;;
  upfront|retry|accelerated)
    seed="$r18/cold/d10/solution/certificate"
    pin d7516a40a68d69e9c2bfb90ca33d03289f38ee3b8e866de2953010f5b180e6c6 4cd93e0f19b372a8f16fc5743ec9afd785d5ef77395377d8ba496cc5c651cb6a
    opts=(--bundle-slots 384 --mutation-cursor 16)
    if [[ $arm == accelerated ]]; then
      "$run" "$r19" "$frozen" "$seed" "$out/a" "$cpu" 48000000000 958 50 "${opts[@]}"
    elif [[ $arm == upfront ]]; then
      "$run" "$frozen" "$prior" "$seed" "$out/a" "$cpu" 96000000000 958 50 "${opts[@]}"
    else
      "$run" "$frozen" "$prior" "$seed" "$out/a" "$cpu" 48000000000 958 50 "${opts[@]}"
      time=$(python3 -B -c 'import json,sys; print(958-(json.load(open(sys.argv[1]))["elapsed_ns"]+999999999)//1000000000)' "$out/a/result.json")
      if (( time > 0 )) && grep -q '"restored":false' "$out/a/result.json"; then
        "$run" "$frozen" "$prior" "$seed" "$out/b" "$cpu" 48000000000 "$time" 75 "${opts[@]}"
      fi
    fi
    ;;
  longer)
    seed="$root/edited/b/run"
    pin f85748cece4d515c34e987e8ea6877241a65cbc5665b09e5727ddb5a04b1cc51 dae57adaba4f09dd8e9f69deb6ce14bea44c64c2b02f2133201360426e5773e3
    opts=(--bundle-slots 384 --edited-partners)
    "$run" "$r19" "$frozen" "$seed" "$out/a" "$cpu" 48000000000 825 50 "${opts[@]}" --mutation-cursor 16
    time=$(python3 -B - "$out/a/result.json" <<'PY'
import json,sys
j=json.load(open(sys.argv[1]))
d=j["discovery"]
w=d["widths"]
gain=w["peak_n"]*w["opening_d"]>w["opening_n"]*w["peak_d"]
print(825-(j["elapsed_ns"]+999999999)//1000000000 if d["passes"]==16 and gain else 0)
PY
)
    if (( time >= 90 )); then
      "$run" "$r19" "$frozen" "$out/a/run" "$out/b" "$cpu" 48000000000 "$time" 50 "${opts[@]}" --mutation-cursor 32
    fi
    ;;
  structure601|structure604)
    seed="$r18/cold/d10/solution/step-0"
    proof=e06f578cffe7a87c8e2e252e272b6d06c6a0c4ed78b713f8d9981355c94d19d2
    if [[ $arm == structure604 ]]; then
      seed="$(dirname "$r18")/atg-ab.AcpRA1PF/proofs/d10/lower"
      proof=e19ebcf8397b03bf92897c775278b2c2d5b817298b9bef3d0ca359c04c4a6243
    fi
    [[ $(sha256sum "$seed/proof.txt"|cut -d' ' -f1) == "$proof" ]]
    "$run" "$r19" "$frozen" "$seed" "$out/a" "$cpu" 20000000000 600 proof \
      --bundle-slots 384 --edited-partners --refresh-challengers
    ;;
  *) exit 2 ;;
esac
