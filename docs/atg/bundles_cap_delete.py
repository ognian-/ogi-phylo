"""Exact irredundancy proof in the hard LP, conditional on the old paid set."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from bundles_cap import price
from bundles_cap_pool import task
from foundry_face import digest, require

UNIT = 10**8


def lift(g, active, x):
    """Repair occurrence demands first, since no site coefficient is negative."""
    A = g.bank.rows[active]
    b = g.b[active]
    require(
        A[:, : g.bank.sites].data.min(initial=0) >= 0
        and min(x) >= -1e-6
        and max(x) < 10000,
        "domain",
    )
    y = np.maximum(0, np.ceil(x * UNIT)).astype(np.int64)
    require(
        max(int(np.max(abs(A.data))), int(max(b)))
        * int(max(np.diff(A.indptr)))
        * 10000
        * UNIT
        < 2**62,
        "accumulation",
    )
    for use_sites in (False, True):
        deficit = b * UNIT - A @ y
        for i in np.flatnonzero(deficit > 0):
            row = A.getrow(i)
            can = np.flatnonzero((row.indices < g.bank.sites) & (row.data > 0))
            if not len(can):
                require(
                    not use_sites and min(row.data) > 0,
                    "only nonnegative occurrence demands may lack sites",
                )
                k = 0
            elif use_sites:
                k = can[0]
            else:
                continue
            y[row.indices[k]] += int((deficit[i] + row.data[k] - 1) // row.data[k])
            require(max(y) < 10000 * UNIT, "repair overflow")
    require(min(A @ y - b * UNIT) >= 0, "infeasible repair")
    return y


def check(g, active, extra, Y, goal):
    require(
        Y.shape == (len(extra), g.bank.columns)
        and len(extra) <= 64
        and min(np.diff(extra)) > 0
        and not len(np.intersect1d(active, extra)),
        "witness layout",
    )
    # Bank.evaluate checks integer products for unscaled RHS. Check the
    # scaling subtraction separately.
    bound = (
        int(abs(g.bank.rows.data).max())
        * int(np.diff(g.bank.rows.indptr).max())
        * int(Y.max())
        + int(g.b.max()) * UNIT
    )
    require(
        bound < 2**63 and int(Y.max()) * g.bank.sites < 2**63, "scaled accumulation"
    )
    sl = g.bank.evaluate(Y) - g.b[:, None] * (UNIT - 1)
    require(
        sl[active].min() >= 0
        and np.array_equal(sl[extra] < 0, np.eye(len(extra), dtype=bool)),
        "failed removal",
    )
    totals = g.bank.base * UNIT + Y[:, : g.bank.sites].sum(axis=1)
    require(max(totals) <= goal * UNIT, "cost")
    return totals


def run(root, archive, check_only):
    t = time.process_time()
    folder = root / "fresh"
    g, active, pin = task(archive, "fresh")
    r = json.loads((folder / "pruned.json").read_text())
    require(r["pin"] == pin, "foreign coordinates")
    paid = np.load(folder / "pruned.npz")["mass"]
    extra = np.array(r["selected"], np.int64)
    require(
        np.isin(np.flatnonzero(paid), np.union1d(active, extra)).all()
        and min(paid[extra]) > 1e-10,
        "stale selection",
    )
    archive_file = folder / "deletions.npy"
    if not check_only:
        points = []
        for i in extra:
            keys = np.union1d(active, extra[extra != i])
            _, x, _ = price(g, keys, [])
            points.append(lift(g, keys, x))
        np.save(archive_file, np.array(points))
    totals = check(g, active, extra, np.load(archive_file), 622)
    proof = folder / "certificate/proof.txt"
    receipt = json.loads((folder / "receipt.json").read_text())
    require(digest(proof) == receipt["proof"], "mismatched positive receipt")
    result = {
        "numbers": totals.tolist(),
        "unit": UNIT,
        "catalog": pin,
        "witnesses": digest(archive_file),
        "proof": receipt["proof"],
    }
    if not check_only:
        (folder / "deletions.json").write_text(json.dumps(result, indent=2) + "\n")
        (folder / "deletions.cpu").write_text(str(time.process_time() - t) + "\n")
    require(
        result == json.loads((folder / "deletions.json").read_text()), "changed costs"
    )
    print(len(extra), min(totals) / UNIT, max(totals) / UNIT, time.process_time() - t)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("--archive", type=Path, default=Path("../ogi-phylo-results"))
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    run(a.out, a.archive, a.check)
