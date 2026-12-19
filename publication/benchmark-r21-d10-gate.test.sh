#!/usr/bin/env bash
# Read the original R20 archives without launching a solver. Synthetic
# rows exercise the scorer alone and cannot serve as qualification trials.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo "usage: $0 R20_ARCHIVE NEW_DIR" >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$here/benchmark-r21-d10-gate
r20=$(realpath -e -- "$1")
bin=$r20/final/install/bin/larch3
sha=$(sha256sum <"$bin" | cut -d' ' -f1)
mkdir -- "$2"
cd -P -- "$2"
reject() {
    local rc=0
    "$@" >negative.out 2>negative.err || rc=$?
    [[ $rc == 1 ]] || { echo "expected rejection (got $rc): $*" >&2; exit 1; }
}
"$tool.sh" freeze "$bin" frozen
frozen=frozen/program/benchmark-r21-d10-gate.sh
(cd frozen && sha256sum --quiet -c inputs.sha256)
reject "$frozen" run "$bin" d1 frozen
reject "$frozen" collect /bin/false "$r20/public" wrong
reject "$frozen" collect "$bin" "$r20/comparison" wrong
[[ ! -e wrong ]]
rc=0
"$frozen" collect "$bin" "$r20/public" audit >audit.log || rc=$?
[[ $rc == 3 ]]
(cd audit && sha256sum --quiet -c SHA256SUMS && cd r20 && sha256sum --quiet -c SHA256SUMS)
[[ $(tail -n1 audit/summary.tsv | cut -f1-10,12-13,15-16) == $'FAIL\td10\tpublic\t2\t2\t629\t628\t2\t0\t0\t629\t624\t629\t624' ]]
[[ $(wc -l <audit/banks.tsv) == 43 && $(wc -l <audit/r20/stages.tsv) == 43 ]]
for p in cold repeat; do cmp "audit/$p.json" "$r20/public/$p/d10/replay.json"; done
echo >>frozen/program/benchmark-r21-d10-gate.awk
reject "$frozen" collect "$bin" frozen wrong
grep -q 'qualification tools changed' negative.err

mkdir synthetic
cd synthetic
data=../audit/r20
score=(awk -v binary="$sha" -f "$tool.awk" launches runs stages gates.tsv)
for defect in pass miss literal split failed budget stale same mixed cap; do
    cp "$data/launches.tsv" launches
    cp "$data/stages.tsv" stages
    awk -v defect="$defect" -F '\t' 'BEGIN{OFS=FS}
        NR>1{
            $18=628; $20=1; $22=0; $24=$26="PASS"
            if(NR==2 && (defect=="miss" || defect=="split")){
                $18=627; $20=2; $22=-1; $24=$26="FAIL"
            }
            if(NR==3 && (defect=="literal" || defect=="split")){
                $16=630; $21=1; $23=$26="FAIL"; $28="certificate"
            }
            if(NR==2 && defect=="failed"){
                $15="REPLAY_FAILED"; $16=$18=$19="-"; $23=$24=$25=$26="FAIL"; $47=2
            }
        }
        {print}' "$data/runs.tsv" >runs
    awk -v mode=public -f "$data/benchmark-r20-release.awk" "$data/benchmark-r20-release.tsv" \
        "$data/R20-budgets.tsv" "$data/R20-public.tsv" launches runs
    case "$defect" in
        pass|miss|literal|split|failed)
            "${score[@]}" >"$defect.tsv"
            want=FAIL
            if [[ $defect == pass ]]; then want=PASS; fi
            [[ $(tail -n1 "$defect.tsv" | cut -f1) == "$want" ]]
            if [[ $defect == split ]]; then
                [[ $(tail -n1 split.tsv | cut -f8-10) == $'1\t1\t0' ]]
            fi
            continue ;;
        budget) sed -i '2s/1040000000000/1040000000001/' runs ;;
        stale) sed -i '2s/\t629\t628\t621\t/\t629\t621\t621\t/' runs ;;
        same) sed -i '3s/\trepeat\t/\tcold\t/' launches ;;
        mixed) sed -i "3s/$sha/other/" runs ;;
        cap) awk -F '\t' 'BEGIN{OFS=FS} NR==2{$27=$14-1} {print}' "$data/stages.tsv" >stages ;;
    esac
    reject "${score[@]}"
done
echo 'R21 d10 archived native replays, stage audits and pair scoring passed'
