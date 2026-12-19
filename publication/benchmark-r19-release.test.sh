#!/usr/bin/env bash
# Small serial exercise plus independent unit tests for the pair gate.
# Keep the deliberately failed cases and synthetic rows out of benchmarks.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo "usage: $0 BIN NEW_DIR CPU" >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$here/benchmark-r19-release.sh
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
    $1=="d5"{if($5!=2||$6!=2||$8!=392||$9!=392||$19!="PASS"||$22!="OFF_BUDGET"||$23!="FAIL")exit 1;++n}
    $1=="d2"{if($5!=2||$6||$8!="-"||$20!=2||$22!="OFF_BUDGET"||$23!="FAIL")exit 1;++n}
    $1=="d3"{if($2!=9364||$3!=8010||$4!=8010||$22!="MISSING")exit 1;++n}
    $1=="Startmat"{if($5||$22!="MISSING")exit 1;++n}
    END{if(n!=4)exit 1}' sample/report/gates.tsv
[[ $(tail -n1 sample/report/summary.tsv |cut -f1-4,19-21) == $'UNMATCHED\t2\t4\t2\t2\t0\t0' ]]
[[ $(awk -F '\t' '$1=="d5"{print $35}' sample/report/variation.tsv) == 18446744073709551615 ]]
[[ $(awk -F '\t' '$1=="d2" && $3=="SOLVE_FAILED"{n++}END{print n}' sample/stages.tsv) == 2 ]]
cmp sample/stages.tsv sample/report/stages.tsv
cmp sample/crossings.tsv sample/report/crossings.tsv
# Model a lost harness after the timer saved a successful solve. Only
# replay can run again. A sealed attempt and changed settings are refused.
cp -R sample/cold/d5 "$tmp/unfinished"
mv "$tmp/unfinished/SHA256SUMS" "$tmp/original-manifest"
mv "$tmp/unfinished/replay.time" "$tmp/original-replay-time"
printf 'partial replay\n' > "$tmp/unfinished/replay.json"
sed -i "s|$PWD/sample/program/larch3|$bin|g; s|$PWD/sample/cold/d5|$tmp/unfinished|g" "$tmp/unfinished/commands"
finish=(taskset -c "$3" "$tool" finish "$bin" d5 "$tmp/unfinished" 12 1 4096 12000000000 24000000000)
if "${finish[@]}" 18446744073709551614 > "$tmp/changed.log" 2>&1; then exit 1; fi
"${finish[@]}" 18446744073709551615 > "$tmp/finished.log"
cmp "$tmp/unfinished/solve.time" sample/cold/d5/solve.time
cmp "$tmp/unfinished/replay.json" sample/cold/d5/replay.json
grep -qx 'partial replay' "$tmp/unfinished"/interrupted.*/replay.json
if "${finish[@]}" 18446744073709551615 > "$tmp/sealed.log" 2>&1; then exit 1; fi
"$tool" collect "$tmp/finished-report" "$tmp/unfinished" > "$tmp/recheck.log"
awk -F '\t' '
    NF!=26{exit 1}
    $1=="d5" {if($6!="hit" || $9!=392 || $10+$11!=$12 || $10+$15!=$17 || $11+$16!=$18)exit 1; ok++}
    $1=="d2" {if($6!="failed" || $10!="-" || $12!="-")exit 1; failed++}
    END{if(ok!=6 || failed!=6)exit 1}' sample/crossings.tsv
# Model an interrupted call followed by a successful repeat. Preserve a
# large integer pack numerator, absent parent, and whole-stage timings.
mkdir "$tmp/metrics"
cat > "$tmp/metrics/RUN.json" <<'JSON'
{"work":15,"verify_work":8,"proof_stages":2,"winner":1,"checkpoint":1,"campaign":[
{"stage":0,"policy":"opening","work":5,"verify_work":2,"saved":false,"restored":false,"limited":true,"lower":0,"restore_work":1,"startup_work":2,"load_ns":100,"replay_ns":55,"elapsed_ns":190,"end_ns":200,"repeated":false,"restore_limited":true,"parent":null,"refit_rounds":0,"productive":false,"repeated_from":null},
{"stage":1,"policy":"grow","work":8,"verify_work":3,"saved":true,"restored":true,"limited":false,"lower":392,"pack_n":18446744073709551615,"elapsed_ns":290,"end_ns":530,"parent":0,"repeated":true,"repeated_from":0,"productive":true}]}
JSON
"$here/benchmark-r18-release-stages.sh" "$tmp/metrics" > "$tmp/metrics.tsv"
awk -F '\t' '
    NF!=47 {exit 1}
    NR==2 {if($9!="-" || $32!=1 || $33!=2 || $34!=100 || $35!=55 || $36!=190 || $37!=200 ||
             $39!="true" || $40!=-1 || $43!=1 || $44!=-1)exit 1}
    NR==3 {if($16!=15 || $17!=8 || "n"$28!="n18446744073709551615" || $38!="true" ||
             $40!=0 || $42!="true" || $43!=1 || $44!=0)exit 1}
    END{if(NR!=3)exit 1}' "$tmp/metrics.tsv"
# Model a cold run whose first certified crossing follows screening and
# an interrupted opening. These synthetic rows stay outside the archive.
mock=$tmp/screen
mkdir -p "$mock/solution/evidence"
printf '%s\n' '{"verified":true,"lower_available":true,"lower_bound":390,"work":2,"verify_work":3,"elapsed_ns":10}' \
    > "$mock/solution/evidence/RESULT.json"
awk -F '\t' 'BEGIN{OFS=FS} NR==2{$29=23;$30=17} {print}' sample/cold/d5/run.tsv > "$mock/run.tsv"
sed 's/"work":15,"verify_work":8/"work":23,"verify_work":17,"resume":false,"guidance_work":4,"screen_work":8,"screen_verify":5/' \
    "$tmp/metrics/RUN.json" > "$mock/solution/RUN.json"
"$here/benchmark-r18-release-stages.sh" "$mock" > "$tmp/screen.tsv"
awk -f "$here/benchmark-r18-release-crossings.awk" "$here/benchmark-r19-release.tsv" \
    "$mock/run.tsv" "$tmp/screen.tsv" > "$tmp/check.tsv"
awk -F '\t' 'NR>1 && ($6!="hit" || $7!=1 || $10!=23 || $11!=17 || $12!=40 || $14!=530){exit 1}
    END{if(NR!=4)exit 1}' "$tmp/check.tsv"
cp "$mock/solution/RUN.json" "$tmp/original.json"
for mutation in 's/"screen_work":8/"screen_work":9/' 's/"screen_verify":5/"screen_verify":4/' \
                's/"checkpoint":1/"checkpoint":true/'; do
    sed "$mutation" "$tmp/original.json" > "$mock/solution/RUN.json"
    if "$here/benchmark-r18-release-stages.sh" "$mock" > "$tmp/table" 2> "$tmp/reason"; then exit 1; fi
    grep -Eq 'unreconciled opening charges|invalid stage index' "$tmp/reason"
done
# Run the local smoke packager away from published qualification ledgers.
mkdir tools
cp -- "$here"/{benchmark-r19-release-solutions.sh,benchmark-r19-release.tsv,benchmark-r13-replay.sh,bench-json.awk} tools/
pack=$PWD/tools/benchmark-r19-release-solutions.sh
for panel in cold repeat; do
    taskset -c "$3" "$pack" "$bin" bundle "$panel" sample >"$panel-pack.log"
    [[ $(cut -f1,2 bundle/solutions/"$panel"/checked.tsv | tail -n1) == $'d5\td5' ]]
done
taskset -c "$3" "$pack" "$bin" bundle >proofs.log
printf 'd5\td5\n' > sample/cold/diagnostic.tsv
taskset -c "$3" "$pack" "$bin" bundle diagnostic sample/cold >diagnostic.log
taskset -c "$3" "$pack" "$bin" bundle >proofs-with-diagnostic.log
# Check membership and identity independently of bundle manifests.
cp sample/cold-report/runs.tsv tools/R19-cold-runs.tsv
cp bundle/solutions/cold/checked.tsv tools/R19-cold-solutions.tsv
taskset -c "$3" "$pack" "$bin" bundle >match-published.log
printf '\n' >> tools/R19-cold-solutions.tsv
if taskset -c "$3" "$pack" "$bin" bundle >wrong-published.log 2>&1; then exit 1; fi
cp bundle/solutions/cold/checked.tsv tools/R19-cold-solutions.tsv
awk -F '\t' 'BEGIN{OFS=FS}$1=="d5"{$58="wrong"}{print}' sample/cold-report/runs.tsv >tools/R19-cold-runs.tsv
if taskset -c "$3" "$pack" "$bin" bundle >wrong-run.log 2>&1; then exit 1; fi
cp sample/cold-report/runs.tsv tools/R19-cold-runs.tsv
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
pins=$here/benchmark-r19-release.tsv
budgets=$here/R19-budgets.tsv
awk -F '\t' 'BEGIN{OFS=FS}
    ARGIND==1{if(FNR==1)print;else if($1=="d5")template=$0;next}
    ARGIND==2{for(i=2;i<=8;i++)config[$1,i]=$i;next}
    FNR==1{next}
    {c=$1;t=$6;l=$7;n=$8
     for(i=1;i<=2;i++){
         $0=template;$1=c;$2=c "-" i;$9=config[c,2];$60=config[c,8]
         for(j=4;j<=8;j++)$j=config[c,j-1]
         $12=$16=$19=t;$13=$18=l;$14=n
         $15=l==t?"optimal":"bounded";$20=t-l;print
     }}' "$OLDPWD/sample/report/runs.tsv" "$budgets" "$pins" > fixture
for mode in pass seed affinity caps binary missing extra fail d3 budget; do
    awk -v mode="$mode" -F '\t' 'BEGIN{OFS=FS}
        NR==2 && mode=="seed"{$60="18446744073709551615"}
        $1=="d3" && mode=="d3"{$18=8009;$20=$19-$18;$24=$25=$26="FAIL"}
        $1=="d3" && mode=="budget"{$7=$7+1}
        NR==3 {
            if(mode=="seed")$60="18446744073709551614"
            if(mode=="affinity")$9="10"
            if(mode=="caps")$7=$7+1
            if(mode=="binary")$3="new_hash"
            if(mode=="missing")next
            if(mode=="extra"){print;$2="third"}
            if(mode=="fail"){$16++;$23=$26="FAIL"}
        }
        {print}' fixture > rows
    awk -f "$here/benchmark-r19-release.awk" "$pins" "$budgets" rows
    case "$mode" in
        pass) want=PASS ;;
        seed|affinity|caps|extra|budget) want=UNMATCHED ;;
        binary) want=MIXED ;;
        missing) want=INCOMPLETE ;;
        fail|d3) want=FAIL ;;
    esac
    [[ $(tail -1 summary.tsv |cut -f1) == "$want" ]]
done
awk -F '\t' 'BEGIN{OFS=FS}$1=="d3"{$18=7969}{print}' fixture > stale
if awk -f "$here/benchmark-r19-release.awk" "$pins" "$budgets" stale >log 2>&1; then exit 1; fi
grep -q 'inconsistent endpoint verdict' log
echo 'serial run, integrity checks and matched pair gate tests passed'
