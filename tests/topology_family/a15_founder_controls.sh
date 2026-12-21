#!/usr/bin/env bash
# Replay A4 exactly, then change only the shuffle seeds. From repository root.
set -euo pipefail
export LC_ALL=C
tool=$(realpath -e "$1")
dest=$(realpath -m "$2")
results=$(realpath -e "$3")
mkdir -p "$dest"
bash publication/benchmark-a4-optimize.sh "$tool" "$dest/control" "$results/larch3-r21.e5SIe8JE" > "$dest/control.log"
python3 -B publication/benchmark-a4-optimize.py "$dest/control"
diff -u <(cut -f1-17,19- publication/A4-B4/optimize.tsv) <(cut -f1-17,19- "$dest/control/optimize.tsv")
set -- "$tool" "$dest" "$results"
# Keep the original driver and audit intact, including their relative input paths.
seeds="1009 1103 1201 1301 1409 1511 1601 1709"
sed -e "s/71 181 293 409 523 619 727 811/$seeds/" \
    -e "s|^here=.*|here=$(pwd)/publication|" publication/benchmark-a4-optimize.sh > "$2/fresh.sh"
bash "$2/fresh.sh" "$1" "$2/fresh" "$3/larch3-r21.e5SIe8JE" > "$2/fresh.log"
python3 -B - "$2/fresh" $seeds <<'PY'
import sys
import runpy
module = runpy.run_path("publication/benchmark-a4-optimize.py")
module["audit"].__globals__["SEEDS"] = tuple(map(int, sys.argv[2:]))
root = module["Path"](sys.argv[1])
rows = list(module["audit"](root))
assert len(rows) == 82
module["table"](root / "optimize.tsv", (root.parent / "control/optimize.tsv").read_text().splitlines()[0], rows)
PY
