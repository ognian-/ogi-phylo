#!/usr/bin/env bash
# Small shell regressions plus an optional native d5 exercise on real inputs.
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
parse() { awk -v keys="$1" -f "$here/bench-json.awk" "$tmp/report"; }
printf '%s\n' '{"upper_bound":400,"steps":[{"upper_bound":1}],"owner":"witness.pb","rule":"singleton-prices"}' > "$tmp/report"
[[ $(parse 'upper_bound owner rule') == $'400\twitness.pb\tsingleton-prices' ]]
reject parse 'absent'
printf '%s\n' '{"steps":[{"lower_bound":11}]}' > "$tmp/report"
reject parse 'lower_bound'
printf '%s\n' '{"verified":true,"verified":false}' > "$tmp/report"
reject parse 'verified'
printf '%s\n' '{"verified":true} garbage' > "$tmp/report"
reject parse 'verified'

# Never borrow a better endpoint from another kind of trial. A fresh miss
# must be visible even when both historical receipts validate.
cat > "$tmp/plan" <<'TSV'
trial	kind	case	s	src	initial	ua	lower	upper
a	replay	d2	-	-	-	-	490	493
b	replay	d2	-	-	-	-	493	500
c	fresh	d2	-	-	503	0	493	493
d	checkpoint	d2	-	-	493	0	493	493
TSV
cat > "$tmp/results" <<'TSV'
trial	kind	case	initial	lower	upper
a	replay	d2	-	490	493
b	replay	d2	-	493	500
c	fresh	d2	503	491	493
d	checkpoint	d2	493	493	493
TSV
gate() { awk -v strict="$1" -f "$here/bench-gates.awk" "$tmp/plan" "$tmp/results"; }
gate 0 > "$tmp/gates"
grep -q $'^replay\td2\t2\t2\t493\t493\t0\t0\tb\ta\tREPLAY_MATCH$' "$tmp/gates"
grep -q $'^fresh\td2\t1\t1\t491\t493.*FRESH_TREE$' "$tmp/gates"
reject gate 1
sed -i 's/^d\tcheckpoint\td2\t493\t493/d\tcheckpoint\td2\t493\t492/' "$tmp/results"
reject gate 0
sed -i '/^d\t/d' "$tmp/results"
reject gate 0
echo 'Benchmark parser and endpoint checks passed.'
(( $# )) || exit 0
[[ $# == 4 && $1 == --binary && $3 == --results-root ]] || {
    echo 'Usage: publication/benchmark-test.sh [--binary FILE --results-root DIR]' >&2; exit 2
}
L=$(realpath -e -- "$2")
root=$(realpath -e -- "$4")
bench=$here/benchmark.sh
"$bench" --mode inputs --results-root "$root" --out "$tmp/inputs"
[[ $(wc -l < "$tmp/inputs/plan.tsv") -eq 43 ]]
reject "$bench" --mode inputs --results-root "$root" --out "$tmp/inputs"
reject "$bench" --mode inputs --results-root "$root" --out "$tmp/no" --cases d5,d5
reject "$bench" --mode replay --binary /bin/false --results-root "$root" --out "$tmp/failed" --cases d5
grep -q INCOMPLETE "$tmp/failed/gates.tsv"
for phase in all checkpoint; do
    dest="$tmp/trial $phase"
    "$bench" --mode "$phase" --binary "$L" --results-root "$root" --out "$dest" --cases d5 \
        --refine --seconds 60 --jobs 2
    "$here/benchmark-metrics.sh" "$dest" > "$tmp/recomputed"
    cmp "$tmp/recomputed" "$dest/metrics.tsv"
    awk -F '\t' 'NF!=38 {exit 1}' "$tmp/recomputed"
done
grep -q REPLAY_MATCH "$tmp/trial all/gates.tsv"
grep -q 'FRESH_' "$tmp/trial all/gates.tsv"
grep -q CHECKPOINT_RETAINED "$tmp/trial checkpoint/gates.tsv"
echo 'Native d5 benchmark checks passed.'
