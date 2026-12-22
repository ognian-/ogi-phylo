#!/usr/bin/env bash
# Full A19.2 replay. No optimum DAG is opened before the prediction lock.
set -euo pipefail
tool=$(realpath "${1:?LARCH3 NEW_WORK_DIR [RESULTS_ROOT]}")
here=$(cd "$(dirname "$0")" && pwd)
data=$(realpath "${3:-$here/../../../ogi-phylo-results}")
cold=$data/larch3-r21.e5SIe8JE/candidate/panels/validation/cold
mkdir "${2:?need a fresh work directory}"
cd "$2"
setup() {
    local sample=${1%-coarse}
    local dir=$cold/$sample/solution
    args=(--source "$dir/witness.pb" --certificate "$dir/certificate" --bounded-chart --block-ranges)
    if [[ $1 != d9-coarse ]]; then args+=(--slack); fi
    if [[ $sample == d7 ]]; then args+=(--repack); fi
}

cases=(d7 d8 d9 d9-coarse)
for sample in "${cases[@]}"; do
    setup "$sample"
    "$tool" optimal-topologies "${args[@]}" --out "$sample" > "$sample.run.json"
done
sha256sum d{7,8,9,9-coarse}/* > predictions.sha256
for sample in "${cases[@]}"; do
    setup "$sample"
    "$tool" verify-topologies "${args[@]}" --result "$sample" > "$sample.verify.json"
done
reject() {
    local name=$1
    shift
    if "$tool" "$@" > "$name.failure.json" 2>&1; then
        echo "accepted negative control $name" >&2
        exit 1
    fi
}

setup d9
reject work optimal-topologies "${args[@]}" --out interrupted --work 10
late_limit=$(python3 -B -c 'import json
spent=json.load(open("d9.run.json"))["work"]
joint=json.load(open("d9/RESULT.json"))["joint_work"]
print(spent-joint//2)')
reject late optimal-topologies "${args[@]}" --out partial --work "$late_limit"
grep -q 'work limit reached' late.failure.json
reject memory optimal-topologies "${args[@]}" --out low-memory --memory-mib 1
test ! -e interrupted && test ! -e low-memory && test ! -e partial
reject mismatched verify-topologies "${args[@]}" --result d9-coarse
mkdir bad
cp d9/* bad/
for file in ranges.tsv bridges.tsv range-conflicts.tsv hierarchy.tsv site-ranges.tsv RESULT.json; do
    printf '\n' >> "bad/$file"
    reject "altered-$file" verify-topologies "${args[@]}" --result bad
    grep -q 'canonical replay differs' "altered-$file.failure.json"
    cp "d9/$file" "bad/$file"
done
awk 'BEGIN {FS=OFS="\t"} NR==2 {$9=0} {print}' d9/ranges.tsv > bad/ranges.tsv
reject support verify-topologies "${args[@]}" --result bad
grep -q 'canonical replay differs' support.failure.json
sha256sum --quiet -c predictions.sha256
python3 -B "$here/a19_tight.py" . "$data"
sha256sum --quiet -c predictions.sha256
