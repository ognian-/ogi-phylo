#!/usr/bin/env bash
# Replay the seven v5 receipts and the combined d4 bound from the study.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
if [[ $# != 3 ]]; then
    echo "Usage: $0 LARCH3 ORIGINS_JOIN PACKING_DIRECTORY" >&2
    exit 2
fi
binary=$(realpath -e -- "$1")
join=$(realpath -e -- "$2")
root=$(realpath -e -- "$3")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
printf 'case\tcontrol\tLB\tUB\tUA\tproof_sha256\tsource_file_sha256\n'
for run in d1-q d3-q alone d4-q common left right; do
    case $run in
        d1-q) d=d1 ;;
        d3-q) d=d3 ;;
        *) d=d4 ;;
    esac
    file=$root/$run
    PATH=/nonexistent "$binary" verify --source "$file/source.pb" --proof "$file/proof.txt" \
        --memory-mib 4096 --verify-work 120000000000 --seconds 1200 > "$tmp/$run.json"
    result=$(awk -v keys='verified proof_version lower_bound upper_bound actual_ua proof_sha256 source_sha256' \
        -f "$here/../../../publication/bench-json.awk" "$tmp/$run.json")
    IFS=$'\t' read -r ok version lb ub ua proof source <<< "$result"
    [[ $ok == true && $version == 5 && $ua == 0 ]]
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$d" "$run" "$lb" "$ub" "$ua" "$proof" "$source"
done
PATH=/nonexistent "$join" "$root/left/source.pb" "$root/left/proof.txt" \
    "$root/right/source.pb" "$root/right/proof.txt" >&2
