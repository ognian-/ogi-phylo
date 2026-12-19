#!/usr/bin/env bash
# Test two equal-score trees against the historical Hamming search DAG.
# The separate reconstruction starts from the saved optimized halves.
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo "usage: $0 RESULTS R19_ARCHIVE TOOLS NEW_OUT CPU" >&2; exit 1; }
A=$(realpath -e -- "$1")
r=$(realpath -e -- "$2")
src=$(realpath -e -- "$3")
mkdir "$4"
o=$(realpath -e -- "$4")
cpu=$5
taskset -pc "$cpu" "$BASHPID" >"$o/affinity"
J=$A/startmat-hamming-one.js9vnYuf
b=$A/controller-commit-check.2f3LGMjY/build/larch3
v=$A/larch3-r18.5ojYkZo9/final/install/bin/larch3
halfa=$J/paired-search/run/witness.pb
halfb=$J/remainder-search/run/witness.pb
dag=$J/full-graft-search/run/source.pb
dc=$r/comparison/continue-dc/run/witness.pb
old=$A/native-plateau-port.V9eldLOr/startmat-serial-native/witness.pb
c=$r/comparison/certify-dc/run
data=${STARTMAT_DATA:-$HOME/matsen/larch/data/startmat}
mat=$data/startmat_no_ancestral.pb.gz
ref=$data/refseq.txt.gz
cd "$o"
mkdir -p tools/larch3_shared
cp "$src"/startmat_hamming_*.py "$src/generate_workloads.py" tools/
cp "$src"/larch3_shared/*.py tools/larch3_shared/
pin() { printf '%s  %s\n' "$2" "$1" >>inputs.sha256; }
pin "$b" 397427dfe539fe0def4f719cdc83c80fafbd0036002c9c7ee80639eadc892acf
pin "$v" 113594911cfcdafce71f9d44bb09d56e720c271e1a14e65ee3d30e7acd36173a
pin "$mat" b4386d3063f60acbc3f9671f0c26dea8238af3b30deab0459f8e7999d3d6341c
pin "$ref" 7967bb554ba007ae65589f1f16a8f59dbd154c8b15b8439ef96576ae76a00073
pin "$halfa" 6d1cb867998c0e52d681fd8458646dbbfa8f3081d0dfb98fee1b9530b9a3c997
pin "$halfb" cafd438b86550f995e89916b63e4acf3e0f895a889f0622ca75a3b1cc7b9b596
pin "$dag" fc26bc0b106ee553558f2667a004d29b3cb20c57239aad627109af65dd77ac6d
pin "$dc" ccb3e418e36e1438c2699b699da14064645b5b7f1461b4d099ac24c7ac1093dd
pin "$old" cdc6962a7349cd1c9f4b0526f2a1f6d576da46133533c318bc1477b43fe73366
pin "$c/source.pb" 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620
pin "$c/proof.txt" 566c068058d6d648f424b54c9f7c2ae7b8a93b87d5e2baa714a18dde2e74c08c
sha256sum tools/*.py tools/larch3_shared/*.py >>inputs.sha256
sha256sum --quiet -c inputs.sha256
run(){
    local label=$1 rc=0
    shift
    printf '%q ' taskset -c "$cpu" "$@" >"$label.cmd"
    echo >>"$label.cmd"
    TIMEFORMAT='%3R %3U %3S'
    { time "$@" >"$label.json" 2>"$label.err" || rc=$?; } 2>"$label.time"
    echo "$rc" >"$label.rc"
    echo "$label $rc $(cat "$label.time")"
    if [[ $rc != 0 && ! ( $rc == 3 && $label == issue-* ) ]]; then cat "$label.err"; return "$rc"; fi
}
exp=(python3 -B "$o/tools/startmat_hamming_experiment.py" --input "$mat" --reference "$ref")
run seam "${exp[@]}" graft --paired "$halfa" --remainder "$halfb" --price-seams "$o/graft.mat.pb"
cmp graft.mat.pb "$J/best-halves-graft.mat.pb"
run assign "${exp[@]}" assign "$o/graft.mat.pb" "$o/assigned" --binary "$b"
cmp assigned/founder.pb "$J/best-halves-graft-assign/founder.pb"
python3 -B - <<'PY'
import json
s=json.load(open("seam.json"))["seam_search"]
assert s["all_proper_edges_complete"] and s["exact_within_completed_seams"]
assert json.load(open("assign.json"))["TOTAL"]==s["independently_scored"]["parsimony_total"]==66974
PY
for trial in dc old; do
    run "merge-$trial" python3 -B "$o/tools/startmat_hamming_optimize.py" merge-chart --binary "$b" \
      --label "$trial" --out "$o/$trial" --source "${!trial}" --source "$dag" --cpus "$cpu" --seconds 660
    w=$o/$trial/witness.pb
    # Each new upper tree needs a new, literal-pinned receipt.
    mkdir "certify-$trial"
    out=$o/certify-$trial/run
    run "issue-$trial" env -i PATH=/nonexistent LC_ALL=C "$v" certify --source "$c/source.pb" \
        --witness "$w" --no-improve --work 40000000000 --seconds 660 --memory-mib 8192 \
        --verify-work 120000000000 --out "$out"
    cmp "$w" "$out/witness.pb"
    cmp "$c/source.pb" "$out/source.pb"
    run "check-$trial" env -i PATH=/nonexistent LC_ALL=C "$v" verify --certificate "$out" \
        --seconds 360 --memory-mib 8192 --verify-work 120000000000
    cp "check-$trial.json" "certify-$trial/verify.json"
    run "audit-$trial" "${exp[@]}" audit "$w" --scope all
    python3 -B - "$trial" <<'PY'
import json,sys,hashlib
t=sys.argv[1]
a=json.load(open(t+"/FINAL.json"))
b=json.load(open("check-"+t+".json"))
assert a["terminal_chart_exact"] and b["verified"] and b["lower_bound"]==52783
s=a["terminal_chart"]["score"]
d=json.load(open("audit-"+t+".json"))
assert d["status"]=="checked" and d["TOTAL"]==s["TOTAL"] and d["actual_UA"]==s["actual_UA"]
assert d["leaves"]==33039 and d["sites"]==29903
assert b["upper_bound"]==s["TOTAL"] and b["actual_ua"]==s["actual_UA"]
assert b["witness_sha256"]==hashlib.sha256(open(t+"/witness.pb","rb").read()).hexdigest()
print(t,s)
PY
done
sha256sum --quiet -c inputs.sha256
find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
