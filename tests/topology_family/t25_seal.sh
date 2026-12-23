#!/usr/bin/env bash
# Seal deterministic files only. Native timing JSON and progress logs vary.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
out=$(realpath -e -- "$1")
publish=$(realpath -e -- "$2")
(
    cd -- "$here"
    sha256sum t25.sh t25_seal.sh t25_{acquire,audit,clock,install,live,paths,recombine,replay,report,small,tariff}.py \
        t25_{clock,protocol,founders}.txt t24_{acquire,live,predict}.py \
        t23_{acquire,forecast,live,report}.py t22_{audit,replay}.py t21_{acquire,live,menu}.py \
        t20_{live,menu}.py t19_{native,replan}.py t18_{founder_addresses,policy}.py \
        t16_founder_starts.py a15_founder{,_native}.py
) > "$publish/t25-driver.sha256"
(
    cd -- "$out"
    cut -f1-10 lineages.tsv > "$publish/t25-acquisition.tsv"
    (
        find . -type f \( -name '*.tsv' -o -name '*.pb' -o -name '*.in' \) -print0 |
            sort -z | xargs -0 sha256sum
    ) > archive.sha256
    sha256sum founders.txt live.sha256 clock.sha256 install.sha256 archive.sha256 live-{0..9}/locks.sha256
) > "$publish/t25-archive.sha256"
(
    cd -- "$publish"
    sha256sum t25-{acquisition,clock,decisions,endpoints,matched,overlap,prefix,recombine,retries,stops,summary,tariff}.tsv \
        t25-{archive,driver,inputs}.sha256
) > "$publish/t25-tables.sha256"
