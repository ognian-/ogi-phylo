#!/usr/bin/env bash
# Post-panel diagnostic. Continue a compact bank produced by the same
# cold solve, without adding external donor rows, advice or premises.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 3 || $# == 5 || $# == 6 )) || die 'usage: benchmark-r17-extend.sh BIN COLD_D10 NEW_DIRECTORY [EXTENSION ordinary|participation [FORK]]'
bin=$(realpath -e -- "$1")
src=$(realpath -e -- "$2")
(cd "$src" && checksums | cmp - SHA256SUMS)
read -r id trial binary _ < "$src/request.tsv"
[[ $id == d10 && $binary == "$(digest "$bin")" ]] || die 'different case or executable'
flags=()
if (( $# >= 5 ));then
    fork=$(realpath -e -- "$4")
    history=("$fork")
    if (( $# == 6 ));then
        history+=("$(realpath -e -- "$6")")
        [[ $(cat "${history[1]}/policy") == "$5" ]] || die 'mismatched policy'
    fi
    case $5 in
        ordinary) ;;
        participation) flags+=(--operand-reserve 2);;
        *) die 'unknown policy';;
    esac
fi
mkdir -- "$3"
cd -- "$3"
parent=$src/solution/certificate
read -r _ _ _ _ _ tree _ _ obs ref < <(row "$here/benchmark-r17-release.tsv" "$id")
literal=$(digest "$src/solution/witness.pb")
read -r old paid < <(fields "$src/solution/RESULT.json" 'lower_bound witness_total')
[[ $paid == "$tree" && $old == "$(fields "$parent/RESULT.json" lower_bound)" ]] || die 'wrong parent'
if (( $# >= 5 ));then
  for fork in "${history[@]}";do
    (cd "$fork" && checksums | cmp - SHA256SUMS)
    previous=$parent
    while read -r label origin n prior low proof;do
        [[ $label == "$id" && $origin == "$trial" && $prior == "$old" && $n =~ ^[1-3]$ &&
           $(fields "$fork/$n/producer.json" prior_proof_sha256) == "$(digest "$parent/proof.txt")" ]] ||
            die 'unrelated extension'
        parent=$fork/$n/run
        [[ $(digest "$parent/proof.txt") == "$proof" && $(digest "$parent/source.pb") == "$literal" &&
           $(fields "$fork/$n/checked.json" 'verified lower_bound upper_bound proof_sha256') == "$(tab true "$low" "$tree" "$proof")" ]] ||
            die 'bad extension'
        old=$low
    done < <(tail -n +2 "$fork/result.tsv" | cut -f1-5,14)
    [[ $parent != "$previous" && -s $parent/discovery.bin ]] || die 'no extension bank'
  done
  echo "$5" > policy
fi
left=96000000000
checks=120000000000
tab case trial stage prior lower work cumulative_extra verify_work replay_work elapsed_ns pack_n pack_d state_rows proof_sha256 > result.tsv
for i in 1 2 3; do
    ((left>=12000000000)) || break
    cap=$((left<48000000000 ? left : 48000000000))
    mkdir "$i"
    sha256sum -- "$parent"/{source.pb,proof.txt,discovery.bin} > "$i/parent.sha256"
    cmd=("$bin" certify --resume "$parent" --out "$PWD/$i/run" --operands --stagger-widths
         --pilot-rounds 16 --branch-percent 0 --work "$cap" --verify-work "$checks" --seconds 750 --memory-mib 8192 "${flags[@]}")
    printf '%q ' env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > "$i/command"
    rc=0
    env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > "$i/producer.json" 2> "$i/producer.err" || rc=$?
    echo "$rc" > "$i/producer.rc"
    [[ $rc == 0 || $rc == 3 ]] || die "step $i failed"
    cmp "$i/producer.json" "$i/run/RESULT.json"
    sha256sum --quiet -c "$i/parent.sha256"
    [[ $(fields "$i/producer.json" prior_proof_sha256) == "$(digest "$parent/proof.txt")" ]] || die 'parent mismatch'
    mkdir "$i/replay"
    cp "$i"/run/{source.pb,proof.txt} "$i/replay/"
    env -i PATH=/nonexistent LC_ALL=C "$bin" verify --certificate "$i/replay" --verify-work 120000000000 \
        --seconds 600 --memory-mib 8192 > "$i/checked.json"
    keys='verified lower_bound upper_bound source_sha256 proof_sha256 observations_sha256 reference_sha256'
    [[ $(fields "$i/producer.json" "$keys") == "$(fields "$i/checked.json" "$keys")" ]] || die 'replay mismatch'
    read -r ok lb ub wit proof seen fixed < <(fields "$i/checked.json" "$keys")
    [[ $ok == true && $lb -ge $old && $tree == "$ub" && $literal == "$wit" &&
       $obs == "$seen" && $ref == "$fixed" && $proof == "$(digest "$i/replay/proof.txt")" ]] || die 'identity mismatch'
    read -r cost meter ns < <(fields "$i/producer.json" 'work verify_work elapsed_ns')
    ((cost<=cap && meter<=checks)) || die 'budget exceeded'
    left=$((left-cost))
    checks=$((checks-meter))
    awk -v name=discovery -f "$here/benchmark-banks.object.awk" "$i/producer.json" > "$i/discovery.json"
    tab "$id" "$trial" "$i" "$old" "$lb" "$cost" "$((96000000000-left))" "$meter" \
        "$(fields "$i/checked.json" verify_work)" "$ns" "$(fields "$i/discovery.json" 'last_pack_n last_pack_d state_rows')" \
        "$proof" | tee -a result.tsv
    parent=$PWD/$i/run
    [[ -s $parent/discovery.bin && $lb -eq $old ]] || break
done
checksums > SHA256SUMS
