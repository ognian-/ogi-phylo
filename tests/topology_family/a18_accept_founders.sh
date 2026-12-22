#!/usr/bin/env bash
# New subsets of the old pooled founder files, ordered by historical index.
set -euo pipefail
tool=$(realpath "$1")
r=$(realpath "$2")
d=$(realpath "$3")
pool="$r/larch3-A16-B16.MlbTX4vQ/pool/pool.list"
for i in 0 1 2 3; do
    name="N$((i+1))"
    awk -v r="$r" -v i="$i" 'NR==1+i||NR==17+i||NR==33+i||NR==106+i||NR==110+i||NR==114+i||NR==118+i {
         sub("^.*/larch3-A", r"/larch3-A"); print }' "$pool" >"$d/$name.list"
    [[ $(wc -l <"$d/$name.list") == 7 ]]
    args=(--source "$(head -1 "$d/$name.list")" --founders "$d/$name.list" --memory-mib 3072 --work 80000000000 --seconds 600)
    "$tool" symbolic-topologies "${args[@]}" --out "$d/$name" >"$d/$name-base.json"
    "$tool" verify-symbolic "${args[@]}" --result "$d/$name" >"$d/$name-base-verify.json"
    tail -1 "$d/$name/expansion.tsv"
done
