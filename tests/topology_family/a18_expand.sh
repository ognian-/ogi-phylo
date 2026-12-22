#!/usr/bin/env bash
# d10 two-contact study. TOOL NEW_DIR [RESULTS_ROOT]
set -euo pipefail
tool=$(realpath "$1")
mkdir "$2"
out=$(realpath "$2")
here=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "${3:-$here/../../../ogi-phylo-results}")
a17="$root/larch3-A17-B17.qrfvZtIE"
j="$a17/acceptance/joint-result"
tree="$root/larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb"
grep '  acceptance/joint-result/repriced.tsv$' "$here/../../publication/benchmark-a17-b17.sha256" | (cd "$a17" && sha256sum --check)
total=$(tail -1 "$j/batches.tsv" | cut -f8)
python3 -B "$here/a17_expand_report.py" obs "$root" "$out"
for suffix in '' _audit _screen; do
    g++ -std=c++20 -O2 -march=native -Wall -Wextra -Werror "$here/a18_expand$suffix.cpp" -lgmpxx -lgmp -o "$out/check$suffix"
done
for dest in "$out" "$out/matched"; do
    match=()
    if [ "$dest" != "$out" ]; then
        mkdir "$dest"
        match=("$out/paths.tsv")
    fi
    "$out/check" "$out/obs.txt" "$j/repriced.tsv" "$total" "$dest/" 1500000 8192 "${match[@]}" >"$dest/discovery.log"
    if [ "$dest" != "$out" ]; then cp "$out"/up-{bridge,end}.tsv "$dest"; fi
    printf '%s\n' "$j/repriced.tsv" "$dest"/{flat-bridge,flat-end,up-bridge,up-end}.tsv > "$dest/both.list"
    args=(--source "$tree" --menus "$dest/both.list" --memory-mib 4864 --seconds 1200 --work 80000000000)
    "$tool" symbolic-topologies "${args[@]}" --out "$dest/both" >"$dest/both-produce.json"
    "$tool" verify-symbolic "${args[@]}" --result "$dest/both" >"$dest/both-verify.json"
    final=$(tail -1 "$dest/both/batches.tsv" | cut -f8)
    "$out/check_audit" "$out/obs.txt" "$j/repriced.tsv" "$total" "$final" "$dest/"
done
"$out/check_screen" "$out/obs.txt" "$j/repriced.tsv" "$total" >"$out/screen.tsv" 2>"$out/screen.log"
python3 -B "$here/a18_expand_report.py" "$root" "$out"
