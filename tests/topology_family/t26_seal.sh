#!/usr/bin/env bash
# Canonical retained receipts. Exclude timestamps, native runtime JSON and progress logs.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
out=$(realpath -e -- "$1")
publish=$(realpath -e -- "$2")
(
    cd -- "$here"
    sha256sum t26.sh t26_seal.sh t26_{acquire,audit,branches,collect,continue,live,mix,packets,replay,report,small,tariff}.py \
        t26_{arms,mix,protocol}.txt t25_{acquire,audit,install,recombine,replay,small,tariff}.py \
        t24_{acquire,predict}.py t23_{acquire,live,report}.py t22_{audit,replay}.py \
        t21_{acquire,live,menu}.py t20_{live,menu}.py t19_{native,replan}.py \
        t18_{founder_addresses,policy,small}.py t16_founder_starts.py a15_founder{,_native}.py
) > "$publish/t26-driver.sha256"
(
    cd -- "$out"
    cp normalized.tsv "$publish/t26-normalized.tsv"
    if [[ -f prospective.sha256 ]]; then
        cp prospective.sha256 "$publish/t26-prospective.sha256"
    fi
    awk 'FNR==1 && NR>1{next} {print}' branches-{0..9}/probes.tsv > "$publish/t26-probes.tsv"
    (
        find prefix-{0..9} open-{0..9} main-{0..9} branches-{0..9} mix-{0..9} \
            -type f \( -name '*.tsv' -o -name '*.pb' -o -name '*.in' -o -name '*.sha256' \) \
            -print0 | sort -z | xargs -0 sha256sum
        sha256sum normalized.tsv verified.tsv comparisons.tsv trajectory.tsv tariff-targets.tsv
    ) > archive.sha256
    sha256sum protocol.sha256 opening.sha256 continuation.sha256 branches.sha256 mix.sha256 archive.sha256
) > "$publish/t26-archive.sha256"
(
    cd -- "$publish"
    sha256sum t26-{budgets,endpoints,footprint,identity,intervals,last-change,matched,normalized,overlap,probes,reconvergence,screens,sources,summary,support,tariff,transfer}.tsv \
        t26-{archive,driver,inputs}.sha256
) > "$publish/t26-tables.sha256"
