"""Find 628 challengers minimizing excess increases over a verified tree vector."""

import argparse
from pathlib import Path
from time import monotonic

import active_parity as ap
import numpy as np
from alternatives_branch import Projection
from construct_records import encode, require
from construct_records_bank import wire
from preserve_branch import bi
from repairs_branch import read
from scipy import sparse
from turns_branch import load


def run(a):
    t = monotonic()
    b, data = load(a.prefix)
    n = b.sites
    anchor = np.loadtxt(a.anchor, dtype=np.int64)
    require(anchor.shape == (n,) and min(anchor) >= 0 and anchor.sum() >= 253, "anchor")
    pr = Projection(b)
    rows = pr.bank.rows
    rhs = pr.bank.rhs
    h = ap.model(pr.bank)
    ids = np.arange(n, dtype=np.int32)
    h.changeColsCost(n, ids, np.zeros(n))
    h.addCols(n, np.ones(n), np.zeros(n), np.full(n, 253.0), 0, [], [], [])
    h.addRow(253.0, 253.0, n, ids, np.ones(n))
    if a.force:
        for i in a.force:
            h.changeColBounds(i - 1, int(anchor[i - 1]), 253.0)
    ap.add(h, sparse.hstack([-sparse.eye(n), sparse.eye(n)], format="csr"), -anchor)
    first = np.unique(
        np.r_[
            sorted(bi.terms(read(a.tree))),
            pr.start(data)["active"],
            np.arange(a.start, len(b.rhs)),
        ]
    )
    first = np.setdiff1d(first, pr.mixed)
    ap.add(h, rows[first], rhs[first])
    seen = set(first)
    log = []
    for stage in range(2):
        if stage:
            h.setOptionValue("presolve", "on")
            require(
                int(h.changeColsIntegrality(n, ids, np.ones(n, dtype=np.uint8))) == 0,
                "integrality",
            )
        for i in range(80):
            left = a.seconds - (monotonic() - t)
            if left <= 0:
                break
            h.setOptionValue("time_limit", float(min(45, left)))
            h.run()
            sol = h.getSolution()
            x = np.array(sol.col_value[:n])
            status = int(h.getModelStatus())
            if not sol.value_valid or status not in (7, 13):
                print("unresolved", status)
                return
            if stage:
                if max(abs(x - np.rint(x))) > 1e-6:
                    break
                x = np.rint(x).astype(np.int64)
            gap = rhs - rows @ x
            bad = np.flatnonzero(gap > 1e-6)
            order = bad[np.argsort(-gap[bad], kind="stable")]
            event = {
                "stage": stage,
                "round": i,
                "u": len(seen),
                "missed": len(bad),
                "distance": float(np.maximum(x - anchor, 0).sum()),
                "elapsed": monotonic() - t,
                "status": status,
            }
            print(event, flush=True)
            log.append(event)
            a.out.with_suffix(".log.json").write_bytes(encode(log))
            if not len(bad):
                if not stage:
                    break
                y = pr.lift(x[None, :])
                require(b.verify(y)[0] == 628, "global check")
                a.out.with_suffix(".point").write_bytes(wire(y))
                print("exact", event)
                return
            if stage and status != 7:
                break
            extra = order[:128]
            require(not (seen & set(extra)), "constraint tolerance")
            seen.update(extra)
            ap.add(h, rows[extra], rhs[extra])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("prefix", "anchor", "tree", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("--seconds", type=int, default=150)
    cli.add_argument("--start", type=int, default=1210600)
    cli.add_argument("--force", type=int, nargs="+")
    run(cli.parse_args())
