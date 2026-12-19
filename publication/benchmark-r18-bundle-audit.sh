#!/usr/bin/env bash
# Audit the two pass-64 d10 continuations and compare their paid supports.
# The checker sees only the source and proof. Checkpoints feed the census.
set -euo pipefail
export LC_ALL=C
[[ $# == 4 ]] || { echo "usage: [CPU=2] $0 BINARY R17_ARCHIVE PANEL NEW_DIR" >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
binary=$(realpath -e "$1")
base=$(realpath -e "$2")
checker=$base/pinned/larch3
parent=$base/extend-d10/1/run
panel=$(realpath -e "$3")
mkdir -- "$4"
out=$(realpath -e "$4")
read -r _ _ _ _ _ tree _ _ obs ref < <(row "$here/benchmark-r18-release.tsv" d10)
[[ $(digest "$checker") == 834cbc109c90abe8e99e21b24805c72dbb537490ddf7b37c6371e4a8fc22290b &&
   $(digest "$parent/source.pb") == 660fbf035ced3cd39d7591e670238a59fd25236217a2cb8da5a2f3c3291260dc &&
   $(digest "$parent/proof.txt") == fa65f1c456ae452609d7a474a08d2c52ddf104e8646e88296b4600ba23064ab4 &&
   $(digest "$parent/discovery.bin") == 3c76a8f558a11da242a66fdd195cd950e1ef8158133f84d61a0ff5f6148ac0be ]]
sha256sum -- "$binary" "$checker" "$parent"/{source.pb,proof.txt,discovery.bin} > "$out/inputs.sha256"
cmp <(cut -d' ' -f1 "$panel/inputs.sha256") <(cut -d' ' -f1 "$out/inputs.sha256")

supports() {
    local file=$2/discovery.bin
    [[ $(head -c8 "$file") =~ ^L3DISC0[12]$ &&
       $(head -c-32 "$file" | sha256sum | cut -d' ' -f1) == "$(tail -c32 "$file" | od -An -v -tx1 | tr -d ' \n')" ]]
    od --endian=little -An -v -tu8 -w8 "$file" |
        gawk -f "$here/benchmark-r16-projection-support.awk" "$2/proof.txt" - |
        sort > "$out/$1.support"
}
supports parent "$parent"
table="$out/R18-bundle.tsv"
identity="verified proof_version lower_bound upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 proof_sha256"
totals="starter_lower lower_bound upper_bound work verify_work peak_bytes elapsed_ns"
discovery="start_pass passes startup_rows state_rows startup_work restore_limit restore_work restore_ns solves pivots pair_probes triple_probes pairs triples last_pack_n last_pack_d"
widths="bundle_slots bundle_rounds bundle_overfull bundle_work bundle_paid bundle_paid_peak bundle_kept bundle_peak bundle_reused bundle_pairs bundle_triples bundle_singles calls checked_all kept_all"
tab arm $totals $discovery $widths replay_work proof_sha256 state_sha256 > "$table"
for arm in ordinary bundle; do
    dir=$panel/$arm
    j=$dir/result.json
    d=$out/$arm.discovery
    w=$out/$arm.widths
    slots=0
    if [[ $arm == bundle ]]; then slots=384; fi
    (cd "$dir" && sha256sum command status result.json replayed.json run/{proof.txt,discovery.bin,source.pb} |
        cmp - outputs.sha256)
    [[ $(cat "$dir/status") == 3 ]]
    cmp "$j" "$dir/run/RESULT.json"
    cmp "$parent/source.pb" "$dir/run/source.pb"
    grep -Fq -- '--operands --stagger-widths --pilot-rounds 16 --branch-percent 0 --work 48000000000 --verify-work 120000000000 --seconds 1200 --memory-mib 8192 ' "$dir/command"
    replay=$out/$arm
    mkdir "$replay"
    cp "$dir/run"/{source.pb,proof.txt} "$replay/"
    taskset -c "${CPU:-2}" env -i PATH=/nonexistent LC_ALL=C "$checker" verify --certificate "$replay" \
        --verify-work 120000000000 --seconds 600 --memory-mib 8192 > "$out/$arm.json"
    [[ $(fields "$j" "$identity") == "$(fields "$out/$arm.json" "$identity")" &&
       $(fields "$j" "$identity") == "$(fields "$dir/replayed.json" "$identity")" &&
       $(fields "$j" 'verified upper_bound observations_sha256 reference_sha256 source_sha256 proof_sha256 prior_proof_sha256') == \
         "$(tab true "$tree" "$obs" "$ref" "$(digest "$parent/source.pb")" "$(digest "$replay/proof.txt")" "$(digest "$parent/proof.txt")")" ]]
    gawk -v name=discovery -f "$here/benchmark-banks.object.awk" "$j" > "$d"
    gawk -v name=widths -f "$here/benchmark-banks.object.awk" "$d" > "$w"
    [[ $(fields "$d" 'restore_percent restored restore_limited checkpointed start_pass passes snapshot_pass interrupted_round branch_work') == \
         "$(tab 0 true false true 64 16 80 false 0)" &&
       $(fields "$w" 'staggered reserve cursor_set calls bundle_slots') == "$(tab true 0 false 16 "$slots")" ]]
    read -r work verify <<< "$(fields "$j" 'work verify_work')"
    read -r rounds over paid peak kept reused <<< "$(fields "$w" 'bundle_rounds bundle_overfull bundle_paid bundle_peak bundle_kept bundle_reused')"
    (( work <= 48000000000 && verify <= 120000000000 &&
       rounds+over == (slots ? 16 : 0) && peak <= slots && kept <= slots*rounds && paid <= kept && reused <= kept ))
    tab "$arm" "$(fields "$j" "$totals")" "$(fields "$d" "$discovery")" "$(fields "$w" "$widths")" \
        "$(fields "$out/$arm.json" verify_work)" "$(digest "$replay/proof.txt")" "$(digest "$dir/run/discovery.bin")" >> "$table"
    supports "$arm" "$dir/run"
done
gawk -f "$here/benchmark-r18-bundle-support.awk" "$out"/{parent,ordinary,bundle}.support \
    "$out"/{ordinary,bundle}/proof.txt > "$out/R18-bundle-support.tsv"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && checksums > SHA256SUMS)
