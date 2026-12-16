"""Measure the exact minimax margin of the three complementary d1 rows."""

import argparse
import json
from fractions import Fraction as Q
from pathlib import Path

import hybrid
from adapt_face import record
from adapt_face_bank import load
from adapt_face_check import rationalize, verify_dual
from adapt_face_lp import Face
from adapt_separate_replay import collect
from flow_records import require


def check(root, out, bank):
    x, rows, old = bank
    selected = json.loads((root / "replay/d1/selected.json").read_text())["d1"]
    keys = []
    for kind, idx, m, n in selected["terms"]:
        if kind == "q":
            t, a = idx
            require(m == n and all(v == 1 for _, v in a), "unit packing")
            keys.append(("q", (tuple(t), tuple(map(tuple, a)))))
    require(len(keys) == 3, "three paid rows")
    full = collect(root, "d1", 2)
    extra = {k: full[k] for k in keys}
    require(len(extra) == 3, "duplicate paid shape")
    slate = x.decode([r for r in selected["terms"] if r[0] != "q"])
    require(
        all(rows[key] == (a, h) for key, (a, h, _) in slate.items()), "outside old bank"
    )
    slate.update({k: (a, h, Q(1)) for k, (a, h) in extra.items()})
    require(hybrid.exact(x.base, slate)[0] == Q(selected["total"]), "invalid packing")
    old_value = Q(old["total"])
    margin = (Q(selected["total"]) - old_value) / 3
    numeric, p, w = Face(rows, old_value - x.base).solve(extra, True)
    print(numeric, margin, w, flush=True)
    require(abs(numeric - float(margin)) < 1e-8, "loose average")
    relaxed = rows | {k: (a, h - margin) for k, (a, h) in extra.items()}
    vector = rationalize(relaxed, p, old_value, x.base)
    verify_dual(x, relaxed, vector, old_value)
    record(
        out / "bundle.json",
        {"margin": str(margin), "keys": keys, "total": str(old_value), "point": vector},
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("separate", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    args.out.mkdir(parents=True)
    check(args.separate, args.out, load("d1", args.out))
