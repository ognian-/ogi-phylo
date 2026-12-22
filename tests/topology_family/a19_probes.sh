#!/usr/bin/env bash
# Native A19 lazy first-answer and any-witness panels on identical A17 menus.
set -euo pipefail
export LC_ALL=C
tool=$(realpath "${1:?TOOL OUTPUT_DIR [palette|reroot]}")
out=${2:?need work directory}
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
data=${A14_DATA:-$here/../../../ogi-phylo-results}
mkdir -p "$out"
if [[ $# == 3 ]]; then
    [[ $3 == palette || $3 == reroot ]]
    for arm in lazy any; do
        args=(--capacity --condition-probes --exact-marks --witnesses --distinguish --regions --overlaps --lazy-probes)
        if [[ $3 == reroot ]]; then args+=(--reroot); fi
        if [[ $arm == any ]]; then args+=(--any-probe); fi
        for step in produce verify; do
            "$here/a14_case.sh" "$tool" d6 "$step" "$out/$3-$arm" "${args[@]}" > "$out/$3-$arm-$step.json"
        done
    done
else
    "$0" "$tool" "$out" palette
    "$0" "$tool" "$out" reroot
    python3 -B "$here/a19_probes.py" "$data" "$out"
fi
