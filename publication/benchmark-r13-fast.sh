#!/usr/bin/env bash
# Pair complete refits on three frozen d3 checkpoints. Both producer and
# isolated proof replay run with no programs on PATH.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-fast: $*" >&2; exit 1; }
(( $# >= 3 && $# <= 6 )) || die 'usage: benchmark-r13-fast.sh BINARY ARCHIVES NEW_DIR [CPU [CASES [ARMS]]]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
base=$(realpath -e -- "$2")
r=$base/larch3-r12.SDetaCcP
legacy=$r/larch3-rounds
cpu=${4:-9}
IFS=, read -ra cases <<< "${5:-d3retained,d3feedback,d3continue}"
IFS=, read -ra arms <<< "${6:-r12,fast}"
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
digest() { sha256sum | cut -d' ' -f1; }
[[ -x $bin && -x $legacy && $(digest < "$legacy") == b98671c3041d854977a44a502f8d27d826bb6006fac594768ff09536101fba69 ]] ||
    die 'missing executable or wrong archived R12 producer'
[[ $cpu =~ ^[0-9]+$ ]] || die 'expected one CPU'
mkdir -- "$3"
dest=$(realpath -e -- "$3")
sha256sum -- "$legacy" "$bin" > "$dest/inputs.sha256"
keys='prior lower_bound upper_bound retained_prior initial_packing_lower packing_lower rows final_rows warm basis basis_used zero_basics awakened paid numerator denominator scans pivots pricing_work converged limited violations rounds added new_paid generation_work round_pivots round_pricing_work work verify_work peak_bytes elapsed_ns'
printf 'case\tarm\t%s\tfull_scans\tpartial_scans\tpriced_rows\tproof_sha256\n' "${keys// /$'\t'}" > "$dest/results.tsv"
for id in "${cases[@]}"; do
    opts=()
    previous=
    work=200000000000
    case "$id" in
        d3retained) src=$base/larch3-activation.r4byyuCr/completion/d3/rows/run
            pin=10824d228ec99dd252ad7c7510819d4c7d9911f7732bb40c0297701e453c0c19 ;;
        d3feedback) src=$r/d3feedback
            pin=9222ba311694a82cb976e939e3722bf3be6061d38f7240983820a841edcbabf9 ;;
        d3continue|d3cold|d3step) src=$r/d3continue
            pin=374721db4d37633cd8097188197edf65207f3e3fa6616cafd953002de872707c
            # Compare progress at a short equal cap without any restart.
            if [[ $id == d3cold ]]; then opts=(--cold); work=32000000000; fi
            if [[ $id == d3step ]]; then opts=(--rounds 1); fi ;;
        d3step2|d3step3|d3step4)
            # Follow the same arm's replayed checkpoint. Each round is
            # a separate invocation, so earlier proofs remain available.
            previous=d3step
            if [[ $id == d3step3 ]]; then previous=d3step2; fi
            if [[ $id == d3step4 ]]; then previous=d3step3; fi
            opts=(--rounds 1) ;;
        *) die "unknown case $id" ;;
    esac
    mkdir -- "$dest/$id"
    for arm in "${arms[@]}"; do
        producer=$bin
        extra=()
        case "$arm" in
            r12) producer=$legacy ;;
            default) ;;
            fast) extra=(--fast) ;;
            *) die "unknown arm $arm" ;;
        esac
        if [[ $previous ]]; then
            src=$dest/$previous/$arm/run
            [[ -f $src/discovery.bin && -f $src/../replay.json ]] ||
                die "run $previous before $id in the same invocation"
            [[ $(digest < "$src/proof.txt") == "$(fields "$src/../replay.json" proof_sha256)" ]] ||
                die "prior certificate changed for $id $arm"
        else
            [[ $(cd -- "$src" && sha256sum source.pb proof.txt discovery.bin | digest) == "$pin" ]] ||
                die "unexpected frozen input for $id"
        fi
        sha256sum -- "$src"/{source.pb,proof.txt,discovery.bin} >> "$dest/inputs.sha256"
        root=$dest/$id/$arm
        mkdir -- "$root" "$root/isolated"
        invoke=(taskset -c "$cpu" env PATH=/nonexistent "$producer" refit --resume "$src"
                --work "$work" --seconds 1800 "${opts[@]}" "${extra[@]}" --out "$root/run")
        verify=(taskset -c "$cpu" env PATH=/nonexistent "$legacy" verify --certificate "$root/isolated"
                --verify-work 120000000000 --seconds 360 --memory-mib 4096)
        { printf '%q ' "${invoke[@]}"; echo; printf '%q ' "${verify[@]}"; echo; } > "$root/commands"
        "${invoke[@]}" > "$root/log.json" 2> "$root/err"
        cmp "$root/log.json" "$root/run/RESULT.json"
        cp -- "$root"/run/{source.pb,proof.txt} "$root/isolated/"
        "${verify[@]}" > "$root/replay.json" 2> "$root/verify.err"
        status=$(fields "$root/replay.json" 'verified lower_bound upper_bound')
        [[ $status == "$(fields "$root/log.json" 'verified lower_bound upper_bound')" &&
           $status == true$'\t'* && $(fields "$root/replay.json" source_sha256) == "$(digest < "$src/source.pb")" ]] ||
            die "unexpected replay for $id $arm"
        hash=$(fields "$root/replay.json" proof_sha256)
        [[ $hash == "$(digest < "$root/run/proof.txt")" ]] || die 'proof hash differs'
        stats=$'NA\tNA\tNA'
        if [[ $arm != r12 ]]; then
            [[ $(fields "$root/log.json" fast) == "$([[ $arm == fast ]] && echo true || echo false)" ]] ||
                die "unexpected pricing mode for $id $arm"
            stats=$(fields "$root/log.json" 'full_scans partial_scans priced_rows')
        fi
        data=$(fields "$root/log.json" "$keys")
        tab "$id" "$arm" "$data" "$stats" "$hash" | tee -a "$dest/results.tsv"
    done
done
for arm in "${arms[@]}"; do
    [[ -d $dest/d3step/$arm/run ]] || continue
    chain=("$r/d3continue" "$dest/d3step/$arm/run")
    for step in d3step2 d3step3 d3step4; do
        [[ -d $dest/$step/$arm/run ]] || break
        chain+=("$dest/$step/$arm/run")
    done
    "$here/benchmark-r13-fast-cohorts.sh" "${chain[@]}" > "$dest/$arm-cohorts.tsv"
done
sha256sum --check --quiet "$dest/inputs.sha256"
