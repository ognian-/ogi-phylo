#!/usr/bin/env bash
# Run the two native campaigns and replay every result. Metrics are kept
# separate from the byte-stable artifacts covered by the pinned manifest.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 4 )); then
    echo "usage: $0 LARCH3 NEW_WORK_DIR [RESULTS_ROOT [LARCH_DATA]]" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
results=$(realpath -e -- "${3:-$here/../../ogi-phylo-results}")
data=$(realpath -e -- "${4:-$HOME/matsen/larch/data}")
founder=$results/$(awk -F '\t' '$1=="d9" {print $2}' "$here/benchmark-r20-release.tsv")
full=$data/testcase/full_dag.pb.gz
merged=$data/larch_merged_dag.pb
optimized=$data/seedtree/seedtree_optimized_MADAG.pb
for input in "$founder" "$full" "$merged" "$optimized"; do
    [[ -f $input && -r $input ]] || { echo "Missing input $input" >&2; exit 1; }
done
mkdir -- "$2"
cd -- "$2"
mkdir metrics
sha256sum -- "$tool" "$founder" "$full" "$merged" "$optimized" > inputs.sha256

run_pair() {
    local tag=$1 source=$2 produce=$3 verify=$4
    shift 4
    "$tool" "$produce" --source "$source" --out "$tag" "$@" | tee "metrics/$tag.json"
    "$tool" "$verify" --source "$source" --result "$tag" "$@" | tee "metrics/$tag.verify.json"
}
run_pair d9 "$founder" optimal-topologies verify-topologies
run_pair d9-count d9/topologies.pb count-topologies verify-count --support
for tag in full merged optimized; do
    identity=()
    if [[ $tag == optimized ]]; then identity=(--leaf-identity node-id); fi
    run_pair "$tag-count" "${!tag}" count-topologies verify-count "${identity[@]}"
    run_pair "$tag" "${!tag}" count-topologies verify-count --support "${identity[@]}"
done
sha256sum --check inputs.sha256
sha256sum --check "$here/benchmark-a1-b1.sha256"
