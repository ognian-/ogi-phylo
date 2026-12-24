#!/usr/bin/env bash
# Retain deterministic requests, biological witnesses and billed receipts.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
out=$(realpath -e -- "$1")
publish=$(realpath -e -- "$2")
(
    cd -- "$here"
    sha256sum t27.sh t27_seal.sh t27_protocol.txt \
        t27_{acquire,audit,collect,depth,neutral,policy,replay,report,search}.py \
        t26_{acquire,audit,branches,collect,continue,depth,live,mix,packets,replay,report,small,tariff}.py \
        t26_{protocol,arms}.txt t25_{acquire,audit,install,recombine,replay,small,tariff}.py \
        t24_{acquire,predict}.py t23_{acquire,live,report}.py t22_{audit,replay}.py \
        t21_{acquire,live,menu}.py t20_{live,menu}.py t19_{native,replan}.py \
        t18_{founder_addresses,policy,small}.py t16_founder_starts.py a15_founder{,_native}.py
) > "$publish/t27-driver.sha256"
(
    cd -- "$out"
    (
        find prefix-{0..9} open-{0..9} main-{0..9} branches-{0..9} neutral-{0..9} regression \
            -type f \( -name '*.tsv' -o -name '*.pb' -o -name '*.in' -o -name '*.sha256' \) \
            -print0 | sort -z | xargs -0 sha256sum
        sha256sum verified.tsv normalized.tsv t27-coefficients.tsv comparisons.tsv tariff-targets.tsv neutral-masks.tsv
    ) > archive.sha256
    if [[ -f prospective.sha256 ]]; then
        cp prospective.sha256 "$publish/t27-prospective.sha256"
    fi
    sha256sum protocol.sha256 t27-protocol.sha256 opening.sha256 continuation.sha256 archive.sha256
) > "$publish/t27-archive.sha256"
(
    cd -- "$publish"
    sha256sum t27-{overlap,normalized,sources,screens,depth,choice,withdraw,probes}.tsv \
        t27-{summary,endpoints,matched,budgets,tariff,neutral,neutral-work,neutral-slots}.tsv \
        t27-{archive,driver,inputs}.sha256
) > "$publish/t27-tables.sha256"
