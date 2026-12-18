#!/usr/bin/env bash
# Test whether extra work for restoring the pass-80 bank avoids a return to
# the first pass-16 state. Keep mutation draws and pilot length fixed.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 4 )) || die 'usage: benchmark-r17-restore.sh BIN R17_ARCHIVE ordinary|participation NEW_DIR'
bin=$(realpath -e -- "$1")
base=$(realpath -e -- "$2")
arm=$3
flags=()
case $arm in
  ordinary) ;;
  participation) flags+=(--operand-reserve 2);;
  *) die 'unknown arm';;
esac
p=$base/next-$arm
(cd "$p" && checksums | cmp - SHA256SUMS)
cmp "$p/3/run/discovery.bin" "$base/fork-$arm/1/run/discovery.bin"
parent=$p/2/run
mkdir -- "$4"
cd -- "$4"
sha256sum -- "$bin" "$parent"/{source.pb,proof.txt,discovery.bin} > inputs.sha256
cmd=("$bin" certify --resume "$parent" --out "$PWD/run" --operands --stagger-widths
    --pilot-rounds 16 --branch-percent 0 --work 120000000000 --verify-work 120000000000
    --seconds 750 --memory-mib 8192 "${flags[@]}")
printf '%q ' env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > command
rc=0
env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > result.json 2> stderr || rc=$?
echo "$rc" > producer.rc
[[ $rc == 0 || $rc == 3 ]] || die 'producer failed'
cmp result.json run/RESULT.json
sha256sum --quiet -c inputs.sha256
[[ $(fields result.json prior_proof_sha256) == "$(digest "$parent/proof.txt")" ]] || die 'parent mismatch'
mkdir replay
cp run/{source.pb,proof.txt} replay/
env -i PATH=/nonexistent LC_ALL=C "$bin" verify --certificate replay --verify-work 120000000000 \
    --seconds 900 --memory-mib 8192 > checked.json
keys='verified lower_bound upper_bound source_sha256 proof_sha256 observations_sha256 reference_sha256'
[[ $(fields result.json "$keys") == "$(fields checked.json "$keys")" ]] || die 'replay mismatch'
read -r _ _ _ _ _ tree _ _ obs ref < <(row "$here/benchmark-r17-release.tsv" d10)
read -r yes lb ub wit proof seen fixed < <(fields checked.json "$keys")
[[ $yes == true && $lb -ge $(fields "$parent/RESULT.json" lower_bound) && $tree == "$ub" &&
   $(digest "$parent/source.pb") == "$wit" && $obs == "$seen" && $ref == "$fixed" &&
   $proof == "$(digest replay/proof.txt)" ]] || die 'identity mismatch'
tab policy parent cap work verify_work restored start_pass passes startup_work rows pack_n pack_d lower state_sha256 proof_sha256 > result.tsv
for dir in "$base/fork-$arm/1" "$p/3" "$PWD";do
    cap=120000000000
    if [[ $dir != "$PWD" ]];then
        cap=$(awk '{for(i=1;i<=NF;i++)if($i=="--work")print $(i+1)}' "$dir/command")
    fi
    f=$dir/run/RESULT.json
    awk -v name=discovery -f "$here/benchmark-banks.object.awk" "$f" > stats.json
    tab "$arm" "$(fields "$f" prior_proof_sha256)" "$cap" "$(fields "$f" 'work verify_work')" \
        "$(fields stats.json 'restored start_pass passes startup_work state_rows last_pack_n last_pack_d')" \
        "$(fields "$f" lower_bound)" "$(digest "$dir/run/discovery.bin")" "$(digest "$dir/run/proof.txt")" >> result.tsv
done
checksums > SHA256SUMS
cat result.tsv
