#!/usr/bin/env bash
# Small serial exercise plus independent unit tests for the pair gate.
# Keep the deliberately failed cases and synthetic rows out of benchmarks.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo "usage: $0 BIN NEW_DIR CPU" >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$here/benchmark-r17-release.sh
bin=$(realpath -e -- "$1")
[[ $3 =~ ^[0-9]+$ ]]
mkdir -- "$2"
cd -- "$2"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
expect_partial() {
    local rc=0
    "$@" || rc=$?
    [[ $rc == 3 ]]
}
{
    printf 'case\tcpus\tseconds\tthreads\tmemory_mib\twork\tverify_work\tseed\n'
    printf 'd5\t%s\t12\t1\t4096\t12000000000\t24000000000\t18446744073709551615\n' "$3"
    printf 'd2\t%s\t12\t1\t4096\t1\t24000000000\t0\n' "$3"
} > test.tsv
expect_partial taskset -c "$3" "$tool" serial "$bin" test.tsv sample >sample.log
(cd sample && sha256sum --quiet -c SHA256SUMS inputs.sha256)
awk -F '\t' '
    $1=="d5"{if($5!=2||$6!=2||$8!=392||$9!=392||$22!="MATCH"||$23!="PASS")exit 1;++n}
    $1=="d2"{if($5!=2||$6||$8!="-"||$20!=2||$22!="MATCH"||$23!="FAIL")exit 1;++n}
    $1=="Startmat"{if($5||$22!="MISSING")exit 1;++n}
    END{if(n!=3)exit 1}' sample/report/gates.tsv
[[ $(tail -n1 sample/report/summary.tsv |cut -f1-4,19-21) == $'INCOMPLETE\t2\t4\t2\t2\t2\t1' ]]
[[ $(awk -F '\t' '$1=="d5"{print $35}' sample/report/variation.tsv) == 18446744073709551615 ]]
[[ $(awk -F '\t' '$1=="d2" && $3=="SOLVE_FAILED"{n++}END{print n}' sample/stages.tsv) == 2 ]]
# Run the local smoke packager away from published qualification ledgers.
mkdir tools
cp -- "$here"/{benchmark-r17-release-solutions.sh,benchmark-r17-release.tsv,benchmark-r13-replay.sh,bench-json.awk} tools/
pack=$PWD/tools/benchmark-r17-release-solutions.sh
for panel in cold repeat; do
    taskset -c "$3" "$pack" "$bin" bundle "$panel" sample >"$panel-pack.log"
    [[ $(cut -f1,2 bundle/solutions/"$panel"/checked.tsv | tail -n1) == $'d5\td5' ]]
done
taskset -c "$3" "$pack" "$bin" bundle >proofs.log
printf 'd5\td5\n' > sample/cold/diagnostic.tsv
taskset -c "$3" "$pack" "$bin" bundle diagnostic sample/cold >diagnostic.log
taskset -c "$3" "$pack" "$bin" bundle >proofs-with-diagnostic.log
cp -R bundle "$tmp/bad-bundle"
printf '\n' >> "$tmp/bad-bundle/solutions/repeat/d5/witness.pb"
if taskset -c "$3" "$pack" "$bin" "$tmp/bad-bundle" >bad-bundle.log 2>&1; then exit 1; fi
if "$tool" collect copied sample/cold/d5 sample/cold/d5 >copied.log 2>&1; then exit 1; fi
cp -R sample/cold/d5 "$tmp/edited"
printf '\n' >> "$tmp/edited/solution/witness.pb"
if "$tool" collect tampered "$tmp/edited" >tampered.log 2>&1; then exit 1; fi
(cd "$tmp/edited" && find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 sha256sum >SHA256SUMS)
if "$tool" collect rehashed "$tmp/edited" >rehashed.log 2>&1; then exit 1; fi
if env -i PATH=/nonexistent LC_ALL=C "$bin" verify --solution "$tmp/edited/solution" >tamper.log 2>&1; then exit 1; fi
# Use a synthetic 11-case panel only in scratch space, directly against
# the aggregation logic. This exercises the success path without lengthy
# research solves or invented results entering a recorded run directory.
cd "$tmp"
pins=$here/benchmark-r17-release.tsv
awk -F '\t' 'BEGIN{OFS=FS}
    FNR==NR{if(FNR==1)print;else if($1=="d5")template=$0;next}
    FNR==1{next}
    {c=$1;t=$6;l=$7;n=$8
     for(i=1;i<=2;i++){
         $0=template;$1=c;$2=c "-" i;$9="11";$12=$16=$19=t;$13=$18=l;$14=n
         $15=l==t?"optimal":"bounded";$20=t-l;print
     }}' "$OLDPWD/sample/report/runs.tsv" "$pins" > fixture
for mode in pass seed affinity caps binary missing extra fail; do
    awk -v mode="$mode" -F '\t' 'BEGIN{OFS=FS}
        NR==3 {
            if(mode=="seed")$60="18446744073709551614"
            if(mode=="affinity")$9="10"
            if(mode=="caps")$7=$7+1
            if(mode=="binary")$3="new_hash"
            if(mode=="missing")next
            if(mode=="extra"){print;$2="third"}
            if(mode=="fail")$23=$26="FAIL"
        }
        {print}' fixture > rows
    awk -f "$here/benchmark-r17-release.awk" "$pins" rows
    case "$mode" in
        pass) want=PASS ;;
        seed|affinity|caps|extra) want=UNMATCHED ;;
        binary) want=MIXED ;;
        missing) want=INCOMPLETE ;;
        fail) want=FAIL ;;
    esac
    [[ $(tail -1 summary.tsv |cut -f1) == "$want" ]]
done
echo 'serial run, integrity checks and matched pair gate tests passed'
