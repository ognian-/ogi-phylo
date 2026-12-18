#!/usr/bin/env bash
# Materialize a proof-only register, then replay it without discovery inputs.
# A native continuation never gets credit for an imported research donor.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r12-audit: $*" >&2; exit 1; }
(( $# == 5 )) || die 'usage: benchmark-r12-audit.sh BINARY R11_DIR R12_DIR NEW_DIR OWNER_LIST'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
u=$(realpath -e -- "$2")
r=$(realpath -e -- "$3")
mkdir -- "$4"
out=$(realpath -e -- "$4")
[[ -x $bin ]] || die 'missing verifier'
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
tab case track version lower upper gap proof_sha256 replay_work origin > "$out/replay.tsv"
tab case tree R11_native prior_best R12_native gain best_verified native_shortfall certified_gap native_proof native_sha256 > "$out/register.tsv"
sha256sum -- "$bin" "$here/ACTIVATION.tsv" "$5" > "$out/inputs.sha256"
replay() {
    local track=$1 src=$2 label=$3 root=$out/$id/$1 key proof
    mkdir -p -- "$root"
    if [[ -f $src/JOIN.txt ]]; then
        cp -- "$src/JOIN.txt" "$root/"
        for part in "$src"/part-*; do
            mkdir -- "$root/${part##*/}"
            cp -- "$part"/{source.pb,proof.txt} "$root/${part##*/}/"
            if [[ -e $part/witness.pb ]]; then cp -- "$part/witness.pb" "$root/${part##*/}/"; fi
        done
        opts=(--joint "$root")
        key='joint_version manifest_sha256'
    else
        cp -- "$src"/{source.pb,proof.txt} "$root/"
        for aux in witness.pb plan.txt; do
            if [[ -e $src/$aux ]]; then cp -- "$src/$aux" "$root/"; fi
        done
        opts=(--certificate "$root")
        key='proof_version proof_sha256'
    fi
    PATH=/nonexistent "$bin" verify "${opts[@]}" --seconds 1200 --memory-mib 4096 \
        --verify-work 120000000000 > "$root/checked.json"
    read -r status lb ub gap obs ref cost version digest < <(
        fields "$root/checked.json" "verified lower_bound upper_bound gap observations_sha256 reference_sha256 verify_work $key")
    [[ $status == true && $obs == "$expected_obs" && $ref == "$expected_ref" &&
       $ub == "$tree" && $gap == "$((ub-lb))" ]] || die "unexpected interval or input identity for $id/$track"
    tab "$id" "$track" "$version" "$lb" "$ub" "$gap" "$digest" "$cost" "$label" >> "$out/replay.tsv"
}
for id in d{1..10}; do
    read -r tree old baseline prior_hash < <(awk -v id="$id" '$1==id{print $2,$3,$6,$12}' "$here/ACTIVATION.tsv")
    read -r expected_obs expected_ref < <(awk -v id="$id" '$1==id{print $7,$8}' "$here/../docs/atg/horizons_intervals.tsv")
    if [[ $id == d4 ]]; then old=11048; fi
    read -r native donor < <(awk -v id="$id" '$1==id{print $2,$3}' "$5")
    if [[ $native == retained ]]; then src=$u/retained/$id/run; else src=$r/$native; fi
    replay native "$src" "$native"
    (( lb >= baseline )) || die "lost a native endpoint for $id"
    if [[ $native == retained ]]; then
        [[ $digest == "$prior_hash" && $lb == "$baseline" ]] || die "changed retained proof for $id"
    fi
    nlb=$lb
    nsha=$digest
    best=$((old > nlb ? old : nlb))
    if [[ $donor != - ]]; then
        replay imported "$r/$donor" "$donor"
        best=$((lb > best ? lb : best))
    fi
    if (( best == old && best > nlb )) && [[ $donor == - ]]; then
        read -r owner expected_hash < <(awk -v id="$id" '$1==id{print $11,$17}' "$here/../docs/atg/horizons_intervals.tsv")
        replay historical "$(dirname -- "$u")/$owner" "$owner"
        [[ $digest == "$expected_hash" && $lb == "$old" ]] || die "historical endpoint mismatch on $id"
    fi
    tab "$id" "$tree" "$baseline" "$old" "$nlb" "$((nlb-baseline))" "$best" "$((best-nlb))" \
        "$((tree-best))" "$native" "$nsha" | tee -a "$out/register.tsv"
done
sha256sum -c --quiet "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
