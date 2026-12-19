#!/usr/bin/env bash
# Assisted d1 experiments from the original R19 archive, one CPU per producer.
set -euo pipefail
(( $# == 3 )) || { echo "usage: $0 R19_DIR NEW_DIRECTORY CPU" >&2; exit 2; }
r19=$(realpath -e -- "$1")
dest=$(realpath -m -- "$2")
cpu=$3
here=$(dirname -- "$(realpath -e -- "$0")")
one=$here/benchmark-r20-d1.sh
bin=$r19/final/install/bin/larch3
mkdir -- "$dest"
mkdir -- "$dest"/{catalog,assisted,width,native}
for source in classic classic-old-cold-transfer;do
    "$one" "$r19" "$bin" "$dest/catalog/$source" "$cpu" "$r19/d1/$source/run" 96000000000 1200 refit --catalog
done
taskset -c "$cpu" python3 -B "$here/benchmark-r20-d1-banks.py" "$dest/catalog" "$dest/banks"
mkdir -- "$dest/subsets"
cp -- "$dest/banks"/{pairs,unit-triples,all-triples}.bank "$dest/subsets/"
run_case(){
    local group=$1 banks=$2 arm=$3 method=$4
    local output=$dest/$group/$arm-$method
    local args=(--append "$dest/$banks/$arm.bank" --catalog)
    if [[ $method == fresh ]];then args+=(--cold);fi
    # Retain capped failures to compare against independently repriced banks.
    if ! "$one" "$r19" "$bin" "$output" "$cpu" "$r19/d1/classic/run" 96000000000 900 refit "${args[@]}";then
        [[ $(cat "$output/producer.exit") == 2 ]] &&
            grep -Fxq 'larch3: refit or verification limit reached' "$output/producer.err" || return 1
    fi
}
for arm in shapes incidence shapes-incidence shapes-cuts full;do
    run_case assisted banks "$arm" fresh
    run_case assisted banks "$arm" retained
done
for arm in pairs unit-triples all-triples;do
    run_case width subsets "$arm" fresh
done
