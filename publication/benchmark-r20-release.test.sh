#!/usr/bin/env bash
# Keep all diagnostic launches, altered pins and synthetic gate rows away
# from real qualification. Use the installed candidate, including its defaults.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo "usage: $0 BIN NEW_DIR CPU" >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
cpu=$3
[[ $cpu =~ ^[0-9]+$ && -x $bin ]]
mkdir -- "$2"
cd -P -- "$2"
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
reject() {
    if "$@" >"$tmp/stdout" 2>"$tmp/stderr"; then
        printf 'unexpected success from %s\n' "$*" >&2
        exit 1
    fi
}
digest() { sha256sum < "$1" | cut -d' ' -f1; }
# Repin only a copy of the comparison schedule so these small checks can
# use one requested CPU. Leave native public settings and all targets alone.
mkdir tools
cp -- "$here"/{benchmark-r20-release.{sh,awk,tsv},R20-{budgets,public}.tsv,benchmark-r16-release-time.c} \
      "$here"/{benchmark-r18-release-stages.sh,benchmark-r18-release-crossings.awk,benchmark-r16-stages.sh,bench-json.awk} tools/
tool=$root/tools/benchmark-r20-release.sh
original=$here/benchmark-r20-release.sh
budgets=$here/R20-budgets.tsv
defaults=$here/R20-public.tsv
pins=$here/benchmark-r20-release.tsv
awk -v cpu="$cpu" -F '\t' 'BEGIN{OFS=FS}
    $1=="d5"{$2=cpu;$3=40;$6=12000000000;$7=24000000000;$8="18446744073709551615"}
    $1=="d2"{$2=cpu;$3=12;$6=1;$8="0"}
    {print}' "$budgets" >tools/R20-budgets.tsv
reject "$tool" run comparison "$bin" d5 cold changed
grep -q 'reference budgets differ' "$tmp/stderr"
sed -i "s/$(digest "$budgets")/$(digest tools/R20-budgets.tsv)/" "$tool"
echo >>tools/R20-public.tsv
reject "$tool" run public "$bin" d5 cold changed
grep -q 'public defaults differ' "$tmp/stderr"
cp "$defaults" tools/
reject "$tool" run public "$bin" Startmat cold changed
reject "$tool" run unknown "$bin" d5 cold changed
reject "$tool" run comparison "$bin" d5 renamed changed
reject "$tool" run public "$bin" d5 repeat changed --seed 1
[[ ! -e changed ]]
for mode in comparison public; do
    mkdir -p "$mode"/{cold,repeat}
    for panel in cold repeat; do
        dir=$mode/$panel/d5
        "$tool" run "$mode" "$bin" d5 "$panel" "$dir" >"$mode/$panel.log"
        (cd "$dir" && sha256sum --quiet -c SHA256SUMS)
        awk -F '\t' -v cpu="$cpu" 'NR==2{
            if($1!="d5" || $9!=cpu || $15!="optimal" || $16!=392 || $18!=392 ||
               $26!="PASS" || $40 || $47)exit 1
        }END{if(NR!=2)exit 1}' "$dir/run.tsv"
        if [[ $mode == public ]]; then
            [[ $(cut -f4-8,10 "$dir/request.tsv") == "$(tail -n1 "$defaults")" ]]
            if head -1 "$dir/commands" | grep -Eq -- '--(seconds|memory|threads|work|verify-work|seed)'; then exit 1; fi
        else
            grep -q -- '--seed 18446744073709551615' "$dir/commands"
        fi
        grep -q -- '--seconds 1200 --memory-mib 8192 --verify-work 120000000000 ' "$dir/commands"
    done
    [[ $(cut -f6 "$mode/cold/d5/launch.tsv") == witness.pb ]]
    renamed=$(cut -f2 "$mode/repeat/d5/launch.tsv").pb
    [[ $(cut -f6 "$mode/repeat/d5/launch.tsv") == "$renamed" ]]
    grep -Fq -- "solve --profile frontier --source $renamed --out solution " "$mode/repeat/d5/commands"
    cmp "$mode/cold/d5/solution/source.pb" "$mode/repeat/d5/$renamed"
    rc=0
    "$tool" strict "$mode" "$mode/report" "$mode"/{cold,repeat}/d5 >"$mode/report.log" || rc=$?
    [[ $rc == 3 ]]
    (cd "$mode/report" && sha256sum --quiet -c SHA256SUMS)
    [[ $(tail -n1 "$mode/report/summary.tsv" |cut -f1-4,19-22) == $'INCOMPLETE\t1\t2\t2\t0\t1\t1\t'"$mode" ]]
    awk -F '\t' '$1=="d5"{if($6!=2||$19!="PASS"||$22!="MATCH"||$23!="PASS")exit 1;++n}
        $1=="d4"{if($3!=11059||$4!=11057||$22!="MISSING")exit 1;++n}
        END{if(n!=2 || NR!=11)exit 1}' "$mode/report/gates.tsv"
    awk -F '\t' '$1=="d5"{if($6!="hit" || $9!=392 || $10+$11!=$12 ||
        $10+$15!=$17 || $11+$16!=$18)exit 1;ok++}END{if(ok!=6)exit 1}' "$mode/report/crossings.tsv"
done
# Simulate interruption right after the solve and before the independent
# replay completes. Refuse changes, preserve leftovers, retain the solve.
dir=comparison/cold/d5
finish=("$tool" finish comparison "$bin" d5 cold "$dir")
reject "${finish[@]}"
cp -R "$dir" "$tmp/original"
mv "$dir"/{replay.time,SHA256SUMS} "$tmp/"
printf 'partial replay\n' >"$dir/replay.json"
reject "$tool" finish comparison "$bin" d5 repeat "$dir"
reject "$tool" finish public "$bin" d5 cold "$dir"
"${finish[@]}" >comparison/finish.log
reject "${finish[@]}"
cmp "$dir/solve.time" "$tmp/original/solve.time"
cmp "$dir/replay.json" "$tmp/original/replay.json"
grep -qx 'partial replay' "$dir"/interrupted.*/replay.json
"$tool" run comparison "$bin" d2 cold comparison/cold/d2 >comparison/failure.log
"$tool" collect comparison comparison/cold-report comparison/cold/{d2,d5} >comparison/cold-report.log
awk -F '\t' '$1=="d2" && $15=="SOLVE_FAILED" && $16=="-" && $26=="FAIL"{n++}
             END{if(n!=1)exit 1}' comparison/cold-report/runs.tsv
awk -F '\t' '$1=="d2" && $6=="failed" && $10=="-"{n++}END{if(n!=3)exit 1}' comparison/cold-report/crossings.tsv
reject "$original" collect comparison "$tmp/budget" "$dir"
reject "$tool" collect comparison "$tmp/copy" "$dir" "$dir"
reject "$tool" collect comparison "$tmp/mixed" "$dir" public/repeat/d5
# Moving a sealed trial is fine. Editing it, even with updated inventory
# hashes, cannot change the measured command, replay, owners or witness.
"$tool" collect comparison "$tmp/relocated" "$tmp/original" >comparison/relocated.log
for defect in commands witness owner replay renamed; do
    edited=$tmp/$defect
    cp -R public/repeat/d5 "$edited"
    case $defect in
        commands) sed -i '1s/$/ --seed 1/' "$edited/commands" ;;
        witness) echo >> "$edited/solution/witness.pb"
                 reject taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "$bin" verify --solution "$edited/solution" ;;
        owner) sed -i 's/"lower_bound": *392/"lower_bound":391/' "$edited/solution/certificate/RESULT.json" ;;
        replay) echo >> "$edited/replay.json" ;;
        renamed) echo >> "$edited/$renamed" ;;
    esac
    reject "$tool" collect public "$tmp/$defect-corrupt" "$edited"
    (cd "$edited" && find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 sha256sum >SHA256SUMS)
    reject "$tool" collect public "$tmp/$defect-rehashed" "$edited"
done
# Synthetic unit cases test the entire scorer without substituting mock
# solutions for real launches. Both modes use the unmodified schedule pins.
cd "$tmp"
for mode in comparison public; do
    awk -v mode="$mode" -F '\t' 'BEGIN{OFS=FS}
        ARGIND==1{if(FNR==1)print;else if($1=="d5")template=$0;next}
        ARGIND==2{for(i=2;i<=8;i++)config[$1,i]=$i;next}
        ARGIND==3{if(FNR==2)for(i=1;i<=6;i++)public[i]=$i;next}
        FNR==1{next}
        {
            c=$1; source=$3; start=$4; ua=$5; t=$6; l=$7; n=$8; obs=$9; ref=$10
            for(i=1;i<=2;i++){
                $0=template; $1=c; $2=c "-" i; $9=config[c,2]
                for(j=4;j<=8;j++)$j=(mode=="public"?public[j-3]:config[c,j-1])
                $60=(mode=="public"?public[6]:config[c,8])
                $10=start; $11=ua; $12=$16=$19=t; $13=$18=l; $14=n
                $15=(l==t?"optimal":"bounded"); $20=t-l; $40=(l==t?0:3)
                $54=source; $55=obs; $56=ref
                print
            }
        }' "$root/$mode/report/runs.tsv" "$budgets" "$defaults" "$pins" >fixture
    score=(awk -v mode="$mode" -f "$here/benchmark-r20-release.awk" "$pins" "$budgets" "$defaults" launches rows)
    for defect in pass seed affinity caps binary different missing extra budget same failed d4 literal opposite \
                  duplicate stale old unknown mixed renamed replay; do
        awk -v defect="$defect" -F '\t' 'BEGIN{OFS=FS}
            NR==2 && defect=="seed"{$60="18446744073709551615"}
            $1=="d4" && defect=="budget"{$7=$7+1}
            $1=="d4" && defect=="old"{$13=11055}
            $1=="d4" && defect=="stale"{$18=11058;$20=$19-$18}
            $1=="d4" && (defect=="d4" || (defect=="opposite" && $2=="d4-1")){
                $18=11058;$20=$19-$18;$22=-1;$24=$26="FAIL"
            }
            $1=="d4" && $2=="d4-2" && (defect=="literal" || defect=="opposite"){
                $16++;$21=1;$23=$26="FAIL";$28="certificate"
            }
            NR==3 {
                if(defect=="seed")$60="18446744073709551614"
                if(defect=="affinity")$9="10"
                if(defect=="caps")$7=$7+1
                if(defect=="binary")$3="new_hash"
                if(defect=="missing")next
                if(defect=="extra"){print;$2="d1-3"}
                if(defect=="failed"){$15="REPLAY_FAILED";$16=$18=$19="-";$23=$24=$25=$26="FAIL";$47=2}
                if(defect=="duplicate")$2="d1-1"
                if(defect=="unknown")$1="Startmat"
                if(defect=="replay")$47=2
            }
            $1=="d1" && defect=="different"{$3="other_binary"}
            {print}' fixture >rows
        awk -v mode="$mode" -v defect="$defect" -F '\t' 'BEGIN{OFS=FS}
            NR==1{print "case","trial","mode","panel","founder_sha256","founder_name";next}
            {
                p=($2~/1$/ || (NR==3 && defect=="same")?"cold":"repeat")
                m=(NR==3 && defect=="mixed"?(mode=="public"?"comparison":"public"):mode)
                name=(p=="cold" || (NR==3 && defect=="renamed")?"witness.pb":$2 ".pb")
                print $1,$2,m,p,$54,name
            }' rows >launches
        case "$defect" in
            pass) want=PASS ;;
            seed|affinity|caps|extra|budget|same) want=UNMATCHED ;;
            binary|different) want=MIXED ;;
            missing) want=INCOMPLETE ;;
            failed|d4|literal|opposite) want=FAIL ;;
            duplicate|stale|old|unknown|mixed|renamed|replay) reject "${score[@]}"; continue ;;
        esac
        "${score[@]}"
        [[ $(tail -n1 summary.tsv |cut -f1,22) == "$want"$'\t'"$mode" ]]
        if [[ $defect == pass ]]; then
            [[ $(tail -n1 summary.tsv |cut -f2-4,20-21) == $'10\t20\t20\t10\t10' ]]
            awk -F '\t' 'NR>1 && $23=="PASS"{if($7==0)bounded++;else if($7==2)exact++}
                END{if(bounded!=4 || exact!=6)exit 1}' gates.tsv
        elif [[ $defect == opposite ]]; then
            awk -F '\t' '$1=="d4" && $12==1 && $13==1 && $15==0 && $23=="FAIL"{ok++}END{if(ok!=1)exit 1}' gates.tsv
        fi
    done
done
# Exercise the entire 48-step range, including the last unpromoted
# receipt after a winning stage. All synthetic metadata stays in scratch.
mkdir -p long/solution
awk -F '\t' 'BEGIN{OFS=FS} NR==2{$29=$30=48;$31=100;$39=0}{print}' \
    "$root/public/cold/d5/run.tsv" >long/run.tsv
{
    printf '{"resume":false,"guidance_work":0,"work":48,"verify_work":48,"proof_stages":48,"winner":46,"campaign":['
    for i in {0..47}; do
        part=step-$i; lower=391
        if [[ $i == 46 ]]; then part=certificate; lower=392; fi
        mkdir "long/solution/$part"
        printf '{"verified":true,"lower_bound":%d,"work":1,"verify_work":1,"elapsed_ns":1}\n' "$lower" \
            >"long/solution/$part/RESULT.json"
        if (( i )); then printf ','; fi
        printf '{"stage":%d,"policy":"grow","work":1,"verify_work":1,"saved":false,"restored":false,"limited":false,"lower":%d,"end_ns":%d}' \
            "$i" "$lower" "$((i+1))"
    done
    printf ']}\n'
} >long/solution/RUN.json
"$here/benchmark-r18-release-stages.sh" long >long/stages.tsv
awk -F '\t' 'NR==49{if($4!=47 || $16!=48 || $17!=48 || $18!=1)exit 1}END{if(NR!=49)exit 1}' long/stages.tsv
awk -f "$here/benchmark-r18-release-crossings.awk" "$pins" long/run.tsv long/stages.tsv >long/crossings.tsv
awk -F '\t' 'NR>1 && ($6!="hit" || $7!=46 || $10!=47 || $11!=47) {exit 1}
    END{if(NR!=4)exit 1}' long/crossings.tsv
# Two independent receipts can have different winners for the proof and
# the saved state. A normal continuation still needs its parent digest.
mkdir -p cold/d5/solution/{certificate,step-1}
printf 'case\ttrial\tstatus\nd5\tfixture\tbounded\n' >cold/d5/run.tsv
(
    cd cold/d5/solution
    perl -MDigest::SHA=sha256,sha256_hex -MJSON::PP=encode_json <<'PERL'
use strict;
use warnings;
sub put {
    open my $h, '>:raw', $_[0] or die $!;
    print {$h} $_[1] or die $!;
    close $h or die $!;
}
my @steps;
for my $i (0,1) {
    my $name = $i ? 'step-1' : 'certificate';
    my $policy = $i ? 'classic' : 'challenger';
    my $state = 'L3DISC01' . chr($i) . ("\0" x 287);
    put("$name/discovery.bin", $state . sha256($state));
    put("$name/source.pb", 'source');
    put("$name/proof.txt", $policy);
    my %common = (restore_work=>0, restore_limited=>0, restored=>0, startup_work=>0);
    my %cost = (work=>1, verify_work=>1);
    put("$name/RESULT.json", encode_json({%cost, verified=>1, lower_available=>1, lower_bound=>391-$i,
        source_sha256=>sha256_hex('source'), proof_sha256=>sha256_hex($policy), starter_policy=>$policy,
        discovery=>{%common, checkpointed=>1, state_rows=>1, restore_ns=>0}}));
    push @steps, {%cost, %common, stage=>$i, policy=>$policy, lower=>391-$i, repeated=>0, saved=>1,
        productive=>1, rows=>1, load_ns=>0, replay_ns=>0, elapsed_ns=>1, parent=>undef};
}
put("RESULT.json", encode_json({proof_sha256=>sha256_hex('challenger'),witness_sha256=>sha256_hex('source')}));
put("RUN.json", encode_json({campaign=>\@steps, proof_stages=>2, winner=>0, checkpoint=>1,
                            early_floor=>365, challenger_floor=>366}));
PERL
)
banks=$here/benchmark-r20-release-banks.pl
"$banks" cold/d5 >banks.tsv
awk -F '\t' 'NR==3 && ($5!="classic"||$7!=0||$8!=1||$9!="-"){exit 1}END{if(NR!=3)exit 1}' banks.tsv
sed -i 's/"classic"/"harvest"/' cold/d5/solution/RUN.json
"$banks" cold/d5 >harvest.tsv
sed -i 's/"harvest"/"grow"/' cold/d5/solution/RUN.json
reject "$banks" cold/d5
grep -q 'missing or unexpected primary parent' "$tmp/stderr"
echo 'R20 comparison, public command, recovery, integrity and strict gate tests passed'
