#!/usr/bin/env bash
# Small harness regressions, optionally followed by real d5 and d10 campaigns.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
reject() {
    if "$@" > "$tmp/rejected.stdout" 2> "$tmp/rejected.stderr"; then
        printf 'Unexpected success: %q ' "$@" >&2
        exit 1
    fi
}
harness=$here/benchmark-certify.sh
reject "$harness" --source checkpoint
reject "$harness" --passes -1
reject "$harness" --resume-work 0
reject "$harness" --branch-percent 101

# Distinct metric sets remain separate, even when the diagnostic contains
# commas or words that could be mistaken for a counter name.
cat > "$tmp/discovery" <<'TSV'
d5	tree	candidate	0	{"status":"verified","diagnostic":"b, \"x\", y","new_metric":17,"limited":false}
d5	tree	baseline	0	{"status":"verified","limited":true,"old_metric":9}
TSV
awk -f "$here/benchmark-certify-discovery.awk" "$tmp/discovery" > "$tmp/discovery.tsv"
awk -F '\t' 'NF!=9 || (NR==2 && ($7!=17 || $8!="false" || $9!="-")) ||
    (NR==3 && ($7!="-" || $8!="true" || $9!=9)) {exit 1}' "$tmp/discovery.tsv"
sed 's/"new_metric":17/"new_metric":1,"new_metric":17/' "$tmp/discovery" > "$tmp/duplicate"
reject awk -f "$here/benchmark-certify-discovery.awk" "$tmp/duplicate"

# A stronger historical score is never a substitute for one of these arms.
# The best directory must stay on the original tie owner while the new
# directory giving the next state receives all the continuation costs.
cat > "$tmp/plan" <<'TSV'
case	hl	hu	rl	ru	opening	p	t	ph	founder	tree
d1	100	120	95	120	122	p	t	P	F	T
TSV
cat > "$tmp/stages" <<'TSV'
case	source	arm	pass
d1	tree	candidate	0	96	120	0	24	5	1	-4	0	0	22	19	3	5	4	8	9	10	1	2	3	4	T	Q	-	S	-	a
d1	tree	candidate	1	96	120	0	24	5	1	-4	0	0	15	1	14	2	7	5	4	10	2	3	4	5	T	Q	Q	Z	S	b
d1	tree	baseline	0	89	120	0	31	5	-6	-11	0	0	21	20	1	6	3	4	5	10	2	2	4	4	T	R	-	-	-	c
d1	tree	baseline	1	90	120	0	30	5	-5	-10	0	0	13	1	12	2	5	4	6	10	1	1	3	3	T	Y	R	P	-	d
TSV
summary() {
    awk -v sources=tree -v arms=2 -v passes=1 -v comparison="$tmp/compare" \
        -f "$here/benchmark-certify-summary.awk" "$tmp/plan" "$1"
}
summary "$tmp/stages" > "$tmp/results"
grep -q $'^d1\ttree\t96\t95\t100\t1\t-4\t90\t6\t120\t120\t120\t120\t37\t34\t96\t0\ta$' "$tmp/compare"
awk -F '\t' 'NF!=25 || (NR==2 && ($14!=37 || $15!=7 || $16!=11 || $23!="a" || $24!="b")) {exit 1}' "$tmp/results"
sed '$d' "$tmp/stages" > "$tmp/missing"
reject summary "$tmp/missing"
sed 's/Q	Q	Z	S/Q	X	Z	S/' "$tmp/stages" > "$tmp/parent"
reject summary "$tmp/parent"
sed 's/Q	Q	Z	S/Q	Q	Z	B/' "$tmp/stages" > "$tmp/state"
reject summary "$tmp/state"
sed 's/	T	Q	Q/	F	Q	Q/' "$tmp/stages" > "$tmp/wrong-input"
reject summary "$tmp/wrong-input"
echo 'Fixed-input summary and discovery checks passed.'
(( $# )) || exit 0
[[ $# == 4 && $1 == --binary && $3 == --r5 ]] || {
    echo 'Usage: publication/benchmark-certify-test.sh [--binary FILE --r5 DIR]' >&2; exit 2
}
L=$(realpath -e -- "$2")
R=$(realpath -e -- "$4")
out="$tmp/cold tests"
args=(--binary "$L" --baseline "$R/release" --r5 "$R" --source both --cases d5,d10 --passes 2
      --work 20000000 --seconds 60 --resume-work 20000000 --resume-seconds 60 --jobs 2)
starter=()
if "$L" certify --help 2>&1 | grep -q -- '--branch-percent'; then
    starter=(--starter-work 8000000 --starter-seconds 10 --branch-percent 20)
fi
"$harness" "${args[@]}" "${starter[@]}" --out "$out"
reject "$harness" "${args[@]}" --out "$out"
reject "$harness" --binary "$L" --r5 "$R" --cases d5,d5 --out "$tmp/duplicate-case"
reject "$harness" --binary /bin/false --r5 "$R" --cases d5 --out "$tmp/failed"
[[ ! -e $tmp/failed/comparison.tsv ]]
# Keep the genuine checked d5 proof and change only the discovery status
# in a test producer's metadata. All four variants must still replay.
export CERT_FIXTURE="$out/d5/tree/candidate/pass-0"
cat > "$tmp/fixture" <<'SH'
#!/bin/bash
set -eu
[[ $1 == certify ]]
/bin/cp -R -- "$CERT_FIXTURE/run" run
/bin/sed 's/"discovery":{"status":"[^"]*"/"discovery":{"status":"'"$CERT_STATUS"'"/' \
    "$CERT_FIXTURE/certify.json" > run/RESULT.json
printf '%s\n' "$(< run/RESULT.json)"
SH
chmod +x "$tmp/fixture"
fixture=(--binary "$L" --baseline "$tmp/fixture" --r5 "$R" --cases d5 --passes 0 --work 20000000)
for state in failed rejected limited replay_limited; do
    export CERT_STATUS=$state
    if [[ $state == failed || $state == rejected ]]; then
        reject "$harness" "${fixture[@]}" --out "$tmp/discovery-$state"
        grep -q "discovery $state" "$tmp/rejected.stderr"
        [[ ! -e $tmp/discovery-$state/comparison.tsv ]]
    else
        "$harness" "${fixture[@]}" --out "$tmp/discovery-$state" > "$tmp/$state.log"
    fi
    report="$tmp/discovery-$state/d5/tree/baseline/pass-0/verify.json"
    [[ $(awk -v keys=verified -f "$here/bench-json.awk" "$report") == true ]]
done
awk -F '\t' 'NR>1 && $1=="d5" && $2=="tree" {if($3!=392 || $10!=392 || $9!=0)exit 1; ok++}
    END{if(NR!=5 || ok!=1)exit 1}' "$out/comparison.tsv"
awk -F '\t' 'NF!=31 {exit 1} NR>1 && $1=="d10"{k=$2 FS $3; if ($4==0) sha[$2]=$26;
    if($4 && ($28!=proof[k] || $30!=state[k]))exit 1; proof[k]=$27; state[k]=$29; n++}
    END {if(n!=12 || sha["tree"]==sha["founder"])exit 1}' "$out/stages.tsv"
[[ $(wc -l < "$out/reports.jsonl") -eq $(( $(wc -l < "$out/stages.tsv") - 1 )) ]]
while IFS= read -r line; do
    awk -v keys='case source arm pass checker_sha256 producer_sha256' -f "$here/bench-json.awk" <<< "$line" >/dev/null
done < "$out/reports.jsonl"
"$here/benchmark-certify-starter.sh" "$out" | cmp - "$out/starter.tsv"
[[ $(wc -l < "$out/starter.tsv") -eq $(wc -l < "$out/stages.tsv") ]]
for cmd in "$out"/*/{tree,founder}/{candidate,baseline}/pass-*/certify.cmd; do
    if [[ $cmd == */pass-0/* ]]; then
        grep -q -- 'certify --source ' "$cmd"
        if grep -q -- '--resume' "$cmd"; then exit 1; fi
    else
        grep -q -- 'certify --resume ' "$cmd"
    fi
    if [[ $cmd == */candidate/pass-0/* && ${#starter[@]} -gt 0 ]]; then
        grep -q -- '--starter-work 8000000 --starter-seconds 10' "$cmd"
    elif grep -q -- '--starter-' "$cmd"; then exit 1; fi
    if [[ $cmd == */candidate/* && ${#starter[@]} -gt 0 ]]; then
        grep -q -- '--branch-percent 20' "$cmd"
    elif grep -q -- '--branch-percent' "$cmd"; then exit 1; fi
done
sha256sum --quiet -c "$out/pins.sha256" "$out"/d{5,10}/inputs.sha256
echo 'Native d5/d10 fixed-input and restart checks passed.'
