#!/usr/bin/env bash
# Synthetic accounting checks and optional native continuation on checked fresh data.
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
harness=$here/benchmark-resume.sh
reject "$harness" --passes -1
reject "$harness" --passes 2 --suite "$tmp" --suite "$tmp"
cat > "$tmp/plan" <<'TSV'
chain	suite	trial	case	founder_sha256	initial	target_lower	target_upper	observations_sha256	reference_sha256
s0-d1	0	fresh-d1	d1	founder	910	806	890	obs	ref
s1-d1	1	fresh-d1	d1	founder	910	806	890	obs	ref
TSV
# Two independent fresh solves. The first gets the best lower endpoint
# on pass one and later writes state c while retaining owner b. The second
# supplies the best actual upper endpoint, independently of pass count.
cat > "$tmp/stages" <<'TSV'
chain	pass
s0-d1	0	d1	800	900	0	a	tree0	a	A	-	800	910	2	100	20	-	50	-	1000	1	2	3	4	5	6	A	T0
s0-d1	1	d1	806	900	0	b	tree0	b	B	A	806	910	5	12	2	3	40	12	300	7	8	9	10	0	0	B	T0
s0-d1	2	d1	806	900	0	b	tree0	c	B	B	806	910	5	18	4	9	60	13	300	11	12	13	14	0	0	B	T0
s1-d1	0	d1	799	890	1	d	tree1	d	D	-	799	890	2	22	15	-	20	-	100	1	1	1	1	2	2	D	T1
s1-d1	1	d1	799	890	1	d	tree1	e	D	D	799	890	2	3	5	7	25	9	500	3	3	3	3	0	0	D	T1
s1-d1	2	d1	799	890	1	d	tree1	f	D	D	799	890	2	4	7	12	33	9	500	4	4	4	4	0	0	D	T1
TSV
summary() {
    awk -v passes=2 -v strict="$1" -v results="$tmp/summary" -f "$here/benchmark-resume-summary.awk" "$tmp/plan" "$2"
}
summary 1 "$tmp/stages" > "$tmp/gates"
grep -q $'^d1\t2\t4\t806\t890\t84\t806\t890\t0\t0\ts0-d1\ts1-d1\tb\ttree1\t1\t159\t53\t31\t67.000\t74.000\tCONTINUED_BOTH$' "$tmp/gates"
grep -q $'^s0-d1\td1\t2\t806\t900\t0\tb\ttree0\tc\t130\t26\t12\t' "$tmp/summary"
sed '$d' "$tmp/stages" > "$tmp/incomplete"
reject summary 0 "$tmp/incomplete"
sed 's/c	B	B/c	B	FORGED/' "$tmp/stages" > "$tmp/wrong-parent"
reject summary 0 "$tmp/wrong-parent"
sed 's/b	tree0	c/c	tree0	c/' "$tmp/stages" > "$tmp/tie-owner"
reject summary 0 "$tmp/tie-owner"
sed 's/	890	1	d/	891	1	d/g' "$tmp/stages" > "$tmp/miss"
summary 0 "$tmp/miss" > "$tmp/gates"
grep -q CONTINUED_LOWER "$tmp/gates"
reject summary 1 "$tmp/miss"
echo 'Continuation accounting and owner checks passed.'
(( $# )) || exit 0
[[ $# == 4 && $1 == --binary && $3 == --suite ]] || {
    echo 'Usage: publication/benchmark-resume-test.sh [--binary FILE --suite CHECKED_D_SERIES]' >&2; exit 2
}
L=$(realpath -e -- "$2")
suite=$(realpath -e -- "$4")
args=(--binary "$L" --suite "$suite" --cases d5,d10 --passes 2 --seconds 60 --work 20000000 --jobs 2)
# Even if an archived plan is internally self-consistent it cannot change
# the pinned founder or move a historical endpoint.
plan() {
    awk -v suite=0 -f "$here/benchmark-resume-plan.awk" "$here/../docs/atg/horizons_intervals.tsv" \
        "$here/benchmark-founders.tsv" "$1"
}
plan "$suite/plan.tsv" > "$tmp/expected"
awk 'BEGIN { FS=OFS="\t" } $1=="fresh-d10" { $8-- } {print}' "$suite/plan.tsv" > "$tmp/forged"
reject plan "$tmp/forged"
awk 'BEGIN { FS=OFS="\t" } $1=="fresh-d10" { $5="replaced" } {print}' "$suite/plan.tsv" > "$tmp/forged"
reject plan "$tmp/forged"
# Make a shadow metadata directory without modifying any producer files.
mkdir "$tmp/contaminated"
for path in "$suite"/*; do
    [[ ${path##*/} != fresh-d10 ]] || continue
    ln -s "$path" "$tmp/contaminated/"
done
mkdir "$tmp/contaminated/fresh-d10"
for path in "$suite/fresh-d10"/*; do
    [[ ${path##*/} != solve.cmd ]] || continue
    ln -s "$path" "$tmp/contaminated/fresh-d10/"
done
printf 'solve --donor outside.pb\n' > "$tmp/contaminated/fresh-d10/solve.cmd"
reject "$harness" --binary "$L" --suite "$tmp/contaminated" --out "$tmp/hint" --cases d10 --passes 0
grep -q 'unexpected hints' "$tmp/rejected.stderr"
out="$tmp/check suite"
"$harness" "${args[@]}" --out "$out"
reject "$harness" "${args[@]}" --out "$out"
reject "$harness" --binary "$L" --suite "$suite" --cases d10,d10 --out "$tmp/duplicate"
reject "$harness" --binary /bin/false --suite "$suite" --cases d10 --out "$tmp/failed"
[[ ! -e $tmp/failed/gates.tsv ]]
# Tiny production limit intentionally exercises pass ties. A stronger build
# may also improve the endpoint, but it must always consume the last state.
awk -F '\t' '
    NR==1 {next}
    $3=="d5" { if ($2!=0 || $4!=392 || $5!=392) bad=1; closed++ }
    $3=="d10" { if ($2!=j++ || ($2 && $11!=prev)) bad=1; prev=$10 }
    END{exit bad || closed!=1 || j!=3}
' "$out/stages.tsv"
grep -q 'pass-1/run' "$out/s0-d10/pass-2/certify.cmd"
awk -F '\t' 'NF!=12 {exit 1}' "$out/state.tsv"
sha256sum --quiet -c "$out/pins.sha256" "$out/s0-d10/input.sha256"
echo 'Native d5/d10 continuation checks passed.'
