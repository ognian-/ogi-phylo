#!/usr/bin/env bash
# One independent continuation on an R19 d4 tree. Separate successive
# calls with "+". Use 7r to select the second launch's stage 7.
# A proof restart exposes only source.pb and proof.txt.
set -euo pipefail
export LC_ALL=C
(( $# >= 7 )) || { echo "usage: $0 R19 PRODUCER NEW_DIR CPU 6|7|7r proof|full certify|refit [OPTIONS...] [+ ...]" >&2; exit 2; }
r=$(realpath -e -- "$1")
bin=$(realpath -e -- "$2")
mkdir -- "$3"
out=$(realpath -e -- "$3")
cpu=$4
stage=$5
mode=$6
shift 6
checker=$r/final/install/bin/larch3
panel=cold
if [[ $stage == 7r ]]; then panel=repeat; fi
src=$r/$panel/d4/solution/step-${stage%r}
taskset -pc "$cpu" "$BASHPID" > "$out/affinity"
cd "$out"
# Charge the larger of the two published prefixes in each resource.
case $stage in
    7|7r) left=16000000000; checked=7282471676; elapsed=1704164552987
       proof=fef75fdd3cb1db1a52f1a91d6507b70965a3fbcaca40d7888ab328814751c14c
       if [[ $stage == 7r ]]; then proof=747979180fa05d95ad69d3e9f5231737593c5d52808684e37539a655cebebf39; fi
       bank=21bca34f47dcde8153da0b5b159359e86b04cd995412ba88873f60b6b0a47f4f ;;
    6) left=49000000000; checked=6803586660; elapsed=1627380746887
       proof=da7c8d4db542dcc708e682f39b29813881dd5f63a3ef559ac4ddd0f5558a3f07
       bank=4ee5fa7d38b04a2899908c2c03560ede3a97906d2c7758b6e7b22dacc6bee13d ;;
    *) exit 2 ;;
esac
pin() { printf '%s  %s\n' "$2" "$1" >> inputs.sha256; }
pin "$checker" 21415e4d94072777ca9c51514c73a587b22a203ca97eee1f9ad70d48091a9c55
pin "$src/source.pb" a48778e52e9efa10dd6fa376af52bb375cf3639aa686f258de8678e41a43eedc
pin "$src/proof.txt" "$proof"
pin "$src/discovery.bin" "$bank"
sha256sum "$bin" >> inputs.sha256
sha256sum --quiet -c inputs.sha256
case $mode in
    full) parent=$src ;;
    proof) mkdir proof; cp "$src"/{source.pb,proof.txt} proof/; parent=$out/proof ;;
    *) exit 2 ;;
esac
printf '%s\t%s\t%s\t%s\n' "$stage" "$mode" "$left" "$cpu" > start.tsv
seal_trial() {
    local rc=$?
    cd "$out"
    echo "$rc" > wrapper.exit
    sha256sum --quiet -c inputs.sha256
    find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
}
trap seal_trial EXIT
i=0
invoke() {
    local tag=$1 rc=0
    shift
    local call=(taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "$@")
    printf '%q ' "${call[@]}" > "$tag.cmd"
    echo >> "$tag.cmd"
    TIMEFORMAT='%3R %3U %3S'
    date -u +%FT%TZ > "$tag.start"
    { time "${call[@]}" > "$tag.json" 2> "$tag.err" || rc=$?; } 2> "$tag.time"
    date -u +%FT%TZ > "$tag.end"
    echo "$rc" > "$tag.exit"
    [[ $rc == 0 || ( $tag == produce && $op == certify && $rc == 3 ) ]] || { cat "$tag.err" >&2; return 1; }
}
while (( $# )); do
    mkdir "call-$i"; cd "call-$i"
    op=$1
    shift
    [[ $op == refit || $op == certify ]]
    flags=()
    while (( $# )) && [[ $1 != + ]]; do flags+=("$1"); shift; done
    if (( $# )); then shift; fi
    checks=$((120000000000-checked))
    seconds=$(((3000000000000-elapsed)/1000000000))
    (( left > 0 && seconds > 0 && checks > 0 ))
    invoke produce "$bin" "$op" --resume "$parent" --out "$PWD/run" "${flags[@]}" \
        --work "$left" --verify-work "$checks" --seconds "$seconds" --memory-mib 16384
    cmp produce.json run/RESULT.json
    cmp "$src/source.pb" run/source.pb
    mkdir check
    cp run/{proof.txt,source.pb} check/
    invoke replay "$checker" verify --certificate "$PWD/check" --seconds 1200 --verify-work 120000000000 --memory-mib 8192
    python3 -B - "$left" "$checks" "$seconds" > metrics.tsv <<'PY'
import sys,json,hashlib
from pathlib import Path
assert __debug__
budget,checks,seconds=map(int,sys.argv[1:])
a,b=(json.loads(Path(x+'.json').read_bytes()) for x in ('produce','replay'))
for k in 'verified lower_available upper_available lower_bound upper_bound gap proof_version'.split():
    assert a[k]==b[k],k
assert b['verified'] and b['status']=='verified' and b['upper_bound']==14227 and b['actual_ua']==0
assert b['lower_available'] and b['upper_available'] and b['gap']==14227-b['lower_bound']
assert b['observations_sha256']=='39859f36729feaf0015ecd3ae6c4f5e3c761123ca66c61876fffc5a629cca1e5'
assert b['reference_sha256']=='8a49321f02d50d6cf184a79fe297595ce6911a50a5e57291b785a47bc621c2d4'
for f,key in [('source.pb','source_sha256'),('proof.txt','proof_sha256')]:
    assert b[key]==hashlib.sha256((Path('check')/f).read_bytes()).hexdigest()
assert a['work']<=budget and a['verify_work']<=checks and a['elapsed_ns']<=seconds*10**9
assert a['peak_bytes'] <= 16384 << 20 and b['peak_bytes'] <= 8192 << 20
assert b['verify_work']<=120000000000 and b['elapsed_ns']<=1200*10**9
print(a['work'],a['verify_work'],a['elapsed_ns'],a['lower_bound'],b['verify_work'],b['proof_sha256'],sep='\t')
PY
    read -r w v t lb _ < metrics.tsv
    left=$((left-w)); checked=$((checked+v)); elapsed=$((elapsed+t))
    printf '%s\t%s\t%s\t%s\t%s\n' "$i" "$op" "$lb" "$w" "$left" | tee -a "$out/trace.tsv"
    parent=$PWD/run
    cd "$out"; i=$((i+1))
done
