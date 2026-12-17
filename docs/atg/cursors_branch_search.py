"""Reseparate integral challengers on an archived, augmented d10 relaxation."""

import argparse
import json
from pathlib import Path

import numpy as np
import preserve_branch as br
from alternatives_branch import Projection, panel
from construct_records import encode, require, sha
from construct_records_bank import Bank, decode, wire
from cursors_dual_search import expand
from scipy import sparse


def run(a):
    d = np.load(a.prefix.with_suffix(".npz"))
    prefix = a.start or a.prefix
    rows = sparse.load_npz(prefix.with_suffix(".csr.npz"))
    b = Bank(667, 375, rows, d["B"][: rows.shape[0]], {})
    if a.start:
        extra = json.loads(a.prefix.with_suffix(".extra").read_bytes())
        b = expand(b, [(sorted(u + v), c + p + q) for i, j, c, p, q, u, v in extra])
    require(np.array_equal(d["B"], b.rhs), "price order")
    tag = a.root / a.name
    require(len(b.rhs) == rows.shape[0] or a.start, "incomplete bank")
    points = decode(a.seed.read_bytes(), b"POINTS2")
    if a.check:
        costs = b.verify(points)
        require((costs == a.target).all(), "unexpected replacement cost")
        status = {
            "rows": len(b.rhs),
            "objective": costs.tolist(),
            "points": sha(wire(points)),
        }
        print(status)
        tag.with_suffix(".checked").write_bytes(encode(status))
        return
    pr = Projection(b)
    if a.transfers:
        a.seeds = [a.seed]
        a.drops = [0, 1, 2]
        a.limit = 64
        panel(pr, a, tag)
        return
    pt = points[0, :667]
    sl = br.Solver(pr.bank, pr.start(d), pt, a)
    try:
        tree = sl.visit("")
    except br.Limit:
        print("unresolved")
    except br.bi.Survivor as win:
        x = pr.lift(win.args[0][None, :])
        require(b.verify(x)[0] <= a.target, "invalid witness")
        print("exact assignment", b.objective(x)[0], len(b.rhs))
        tag.with_suffix(".point").write_bytes(wire(x))
    else:
        full = pr.expand(tree)
        exact = br.bi.assess(b, a.target, full)
        tag.with_suffix(".tree").write_bytes(encode(full))
        tag.with_suffix(".leaves").write_bytes(encode(exact))
        print("conditional exclusion", len(exact), len(b.rhs))
    finally:
        tag.with_suffix(".stats").write_bytes(
            encode({"clock": sl.log, "counts": sl.count})
        )
        print(sl.count)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("seed", type=Path)
    cli.add_argument("name")
    cli.add_argument("--start", type=Path)
    cli.add_argument("--near", action="store_true")
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--transfers", action="store_true")
    cli.add_argument("--target", type=int, default=626)
    cli.add_argument("--seconds", type=int, default=220)
    cli.add_argument("--probes", type=int, default=7)
    cli.add_argument("--pivots", type=int, default=0)
    cli.add_argument("--batch", type=int, default=32)
    cli.add_argument("--keep", type=int, default=470)
    cli.add_argument("--rounds", type=int, default=3)
    run(cli.parse_args())
