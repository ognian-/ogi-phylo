#!/usr/bin/env bash
# R19 assisted d4 diagnostics. Inputs and verifier come from archived releases.
# Usage: benchmark-r19-d4.sh RESULTS_ROOT NEW_DIR [FIRST_CPU] [shapes-late|shapes-atg|seed-atg|seed-late|seed-atg-late [PARENT_DIR]]
set -euo pipefail
export LC_ALL=C
root=$(realpath -e -- "${1:?results root}")
mkdir "${2:?fresh output}"
out=$(realpath -e -- "$2")
first=${3:-0}
r18=$root/larch3-r18.5ojYkZo9
bin=$r18/final/install/bin/larch3
stage=$r18/cold/d4/solution/step-6
late=$root/larch3-r12.SDetaCcP/d4late
atg=$root/atg-resume.GAZBbePV/records/new/d4
cmp "$bin" "$r18/pinned/frontier/larch3"
sha256sum "$bin" "$stage"/{source.pb,proof.txt,discovery.bin} "$late"/{source.pb,proof.txt,discovery.bin} "$atg"/{source.pb,proof.txt,bank.txt} > "$out/inputs.sha256"
mkdir "$out"/{atg-proof,late-proof}
cp "$atg"/{source.pb,proof.txt} "$out/atg-proof/"
cp "$late"/{source.pb,proof.txt} "$out/late-proof/"
trial() (
    set -euo pipefail
    local cpu=$((first+$1)) dir=$out/$2 parent=$3
    shift 3
    mkdir "$dir"
    case "$parent" in
      stage) parent=$stage ;;
      /*) ;;
      *) parent=$out/$parent/run ;;
    esac
    local -a common=(taskset -c "$cpu" env -i LC_ALL=C PATH=/nonexistent "$bin")
    local -a args=(refit --resume "$parent" --out "$dir/run" --fast --work 400000000000 --verify-work 120000000000 --memory-mib 8192 --seconds 2400)
    if (( $# )); then args+=(--mode "$mode" --deduplicate "$@"); fi
    printf '%q ' "${common[@]}" "${args[@]}" > "$dir/produce.cmd"
    echo >> "$dir/produce.cmd"
    date -u +%FT%TZ > "$dir/start"
    rc=0
    { time "${common[@]}" "${args[@]}" > "$dir/result.json" 2> "$dir/stderr"; } 2> "$dir/time.txt" || rc=$?
    echo "$rc" > "$dir/produce.code"
    date -u +%FT%TZ > "$dir/produced"
    [[ $rc == 0 || $rc == 3 ]] && [[ -s $dir/run/proof.txt ]] || exit 1
    cmp "$stage/source.pb" "$dir/run/source.pb"
    mkdir "$dir/replay"
    cp "$dir/run"/{source.pb,proof.txt} "$dir/replay/"
    local -a verify=(verify --certificate "$dir/replay" --verify-work 120000000000 --memory-mib 8192 --seconds 1200)
    printf '%q ' "${common[@]}" "${verify[@]}" > "$dir/verify.cmd"
    echo >> "$dir/verify.cmd"
    rc=0
    "${common[@]}" "${verify[@]}" > "$dir/verified.json" 2> "$dir/verify.stderr" || rc=$?
    echo "$rc" > "$dir/verify.code"
    date -u +%FT%TZ > "$dir/end"
    exit "$rc"
)
worker() {
    local rc=0
    set +e
    trial "$@"
    rc=$?
    set -e
    echo "$rc" > "$out/$2.code"
    return "$rc"
}
mode=transfer
case ${4:-full} in
  full) ;;
  seed-atg-late)
    # The complete older transfer, previously priced from its own receipt.
    full=$(realpath -e -- "${5:?recovered ATG experiment}")
    paid=$full/seed-atg/run
    sha256sum "$paid"/{source.pb,proof.txt,discovery.bin} >> "$out/inputs.sha256"
    worker 0 "$4" "$paid" --donor "$late"
    exit 0 ;;
  seed-atg|seed-late)
    # Restore a checked positive slate and basis before admitting the rest.
    full=$(realpath -e -- "${5:?original transfer experiment}")
    paid=$full/${4#seed-}-paid/run
    sha256sum "$paid"/{source.pb,proof.txt,discovery.bin} >> "$out/inputs.sha256"
    if [[ $4 == seed-atg ]]; then
        worker 0 "$4" "$paid" --donor "$atg" --donor-bank "$atg/bank.txt"
    else
        worker 0 "$4" "$paid" --donor "$late"
    fi
    exit 0 ;;
  shapes-late|shapes-atg)
    mode=shapes
    worker 0 "$4" stage --donor "$out/${4#shapes-}-proof"
    exit 0 ;;
  *) echo "unknown experiment" >&2; exit 2 ;;
esac
pids=()
( worker 0 control stage; worker 0 late-paid stage --donor "$out/late-proof" ) & pids+=("$!")
( worker 1 late stage --donor "$late"; worker 1 late-atg late --donor "$atg" --donor-bank "$atg/bank.txt" ) & pids+=("$!")
( worker 2 atg stage --donor "$atg" --donor-bank "$atg/bank.txt"; worker 2 atg-late atg --donor "$late" ) & pids+=("$!")
( worker 3 atg-paid stage --donor "$out/atg-proof"; worker 3 atg-late-paid atg-paid --donor "$out/late-proof" ) & pids+=("$!")
failed=0
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
exit "$failed"
