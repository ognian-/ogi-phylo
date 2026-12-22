#!/usr/bin/env bash
# Replay A18 paired NNI ranking. TOOL NEW_DIR [RESULTS_ROOT].
set -euo pipefail
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
root=$(realpath "${3:-$here/../../../ogi-phylo-results}")
tool=$(realpath "$1")
mkdir "$2"
d=$(realpath "$2")
cp "$tool" "$d/tool"
cp "$root/larch3-A17-B17.qrfvZtIE/acceptance/obs.txt" "$d/obs.txt"
cp "$here/a18_accept_protocol.txt" "$d/protocol.txt"
"$here/a18_accept_founders.sh" "$d/tool" "$root" "$d"
compile_a18_check() {
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$here/$1.cpp" -lgmpxx -lgmp -o "$d/$2"
}
compile_a18_check a18_accept_nominate nominate
compile_a18_check a17_accept audit
python3 -B "$here/a18_accept_lock.py" "$root" "$d"
cmp "$d/d10-accept-lock.sha256" "$here/../../publication/A18-B18/d10-accept-lock.sha256"
python3 -B "$here/a18_accept_full.py" "$root" "$d"
"$here/a18_accept_run.sh" "$d"
python3 -B "$here/a18_accept_collect.py" "$d"
cmp "$d/d10-accept-results.sha256" "$here/../../publication/A18-B18/d10-accept-results.sha256"
python3 -B "$here/a18_accept_validate.py" "$root" "$d"
python3 -B "$here/a18_accept_online.py" "$d"
compile_a18_check a18_accept_lift lift
python3 -B "$here/a18_accept_lift.py" "$root" "$d"
python3 -B "$here/a18_accept_screen.py" "$d"
