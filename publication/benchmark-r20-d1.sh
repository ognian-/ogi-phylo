#!/usr/bin/env bash
# One d1 trial, plus independent replay using the frozen R19 verifier.
set -euo pipefail
export LC_ALL=C
(( $# >= 8 )) || { echo "usage: $0 R19_DIR BINARY NEW_DIRECTORY CPU PARENT WORK SECONDS MODE [OPTIONS...]" >&2; exit 2; }
r19=$(realpath -e -- "$1")
bin=$(realpath -e -- "$2")
out=$(realpath -m -- "$3")
cpu=$4
parent=$(realpath -e -- "$5")
work=$6
seconds=$7
mode=$8
shift 8
check=$r19/final/install/bin/larch3
[[ $(sha256sum < "$check" | cut -d' ' -f1) == 21415e4d94072777ca9c51514c73a587b22a203ca97eee1f9ad70d48091a9c55 ]]
mkdir -- "$out"
cd "$out"
case "$mode" in
    refit) args=(refit --resume "$parent" --out "$out/run" --history --fast "$@");;
    propose) args=(refit --resume "$parent" --out "$out/run" --propose-only --fast "$@");;
    certify) args=(certify --resume "$parent" --out "$out/run" --branch-percent 0 "$@");;
    opening) args=(certify --source "$parent" --out "$out/run" --branch-percent 0 "$@");;
    *) exit 2;;
esac
inputs=("$bin" "$check")
if [[ -d "$parent" ]];then source=$parent/source.pb; inputs+=("$parent"/*)
else source=$parent; inputs+=("$parent");fi
for arg in "$@";do
    if [[ -f $arg ]];then inputs+=("$(realpath -e -- "$arg")")
    elif [[ -d $arg ]];then inputs+=("$arg"/*)
    fi
done
sha256sum -- "${inputs[@]}" > inputs.sha256
invoke_trial(){
    local label=$1 rc=0
    shift
    local cmd=(taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "$@")
    printf '%q ' "${cmd[@]}" > "$label.cmd";echo >>"$label.cmd"
    TIMEFORMAT='%3R %3U %3S'
    { time "${cmd[@]}" > "$label.json" 2> "$label.err" || rc=$?; } 2> "$label.time"
    echo "$rc" > "$label.exit"
    (( rc == 0 )) || [[ $rc == 3 && ( $mode == certify || $mode == opening ) && $label == producer ]] ||
        { cat "$label.err" >&2; return 1; }
}
seal_trial(){
    local rc=$?
    echo "$rc" > wrapper.exit
    sha256sum --quiet -c inputs.sha256
    shopt -s nullglob
    sha256sum -- inputs.sha256 *.exit *.json *.cmd *.time *.err run/* replay/* >files.sha256
}
trap seal_trial EXIT
invoke_trial producer "$bin" "${args[@]}" --work "$work" --seconds "$seconds" --verify-work 120000000000 --memory-mib 8192
cmp producer.json run/RESULT.json
cmp "$source" run/source.pb
mkdir replay
cp run/{source.pb,proof.txt} replay/
invoke_trial checked "$check" verify --certificate "$out/replay" --seconds 600 --verify-work 120000000000 --memory-mib 8192
python3 -B - "$work" <<'PY'
import hashlib, json, sys
from pathlib import Path
p, v = (json.loads(Path(x + ".json").read_bytes()) for x in ("producer", "checked"))
assert p["verified"] and v["verified"] and v["status"] == "verified"
for key in ("lower_bound", "upper_bound", "proof_version", "gap"):
    assert p[key] == v[key]
assert v["upper_bound"] == 11870 and v["actual_ua"] == 0
assert v["source_sha256"] == "5c3b8323043d03fed0c3da2f3585f50d3ff42f89345fb83d4f64d8db2a34de19"
assert v["observations_sha256"] == "bff2e7afed3f381bfd43e59f2bd0f862ce664f7d432dea74ed24771ccb7bbbc6"
assert v["reference_sha256"] == "8d41bcc69d254a3b87a7981adc23195f299500afb56d512ba64848f43587ea2c"
assert v["proof_sha256"] == hashlib.sha256(Path("run/proof.txt").read_bytes()).hexdigest()
assert p["work"] <= int(sys.argv[1]) and max(p["verify_work"], v["verify_work"]) <= 120000000000
assert max(p["peak_bytes"],v["peak_bytes"]) <= 8192 << 20
print(Path.cwd().name,v["lower_bound"],p.get("converged"),p["work"],v["verify_work"],v["proof_sha256"])
PY
