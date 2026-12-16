"""Remove one shape inequality at a time from the three paid on d1."""

import argparse
import json
from fractions import Fraction as F
from pathlib import Path

import adapt_face_bank as bank
import hybrid_search
from adapt_face_check import rationalize, verify_dual
from adapt_separate_replay import collect
from flow_records import require
from response_records import encode


def run(root, out):
    out.mkdir(parents=True)
    x, rows, old = bank.load("d1", out)
    goal = F(old["total"])
    all_rows = collect(root, "d1", 2)
    selected = json.loads((root / "replay/d1/selected.json").read_text())["d1"]
    keys = [
        ("q", (tuple(t), tuple(map(tuple, a))))
        for kind, (t, a), n, d in (item for item in selected["terms"] if item[0] == "q")
    ]
    require(len(keys) == 3, "d1 paid shapes")
    for i, removed in enumerate(keys):
        keep = rows | {k: all_rows[k] for k in keys if k != removed}
        z, _, point = hybrid_search.propose(x, keep)
        print(i, removed, z, flush=True)
        require(z >= goal, "weaker than old")
        p = rationalize(keep, {k: v for k, v in point.items() if v > 1e-10}, z, x.base)
        verify_dual(x, keep, p, z)
        (out / f"omit{i}.json").write_bytes(
            encode({"removed": removed, "dual": str(z), "point": p})
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    run(args.root, args.out)
