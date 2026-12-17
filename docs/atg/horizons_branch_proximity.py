"""Measure excess-coordinate proximity on the admitted higher-distance sample."""

from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from horizons_branch_mask import weights
from horizons_branch_price import matrix
from horizons_branch_roster import domain
from stitches_branch import read


def run(a):
    t = np.loadtxt(a.table, dtype=int, skiprows=1)
    X = domain(a.previous)[:, :667]
    ids = read(a.root / "roster.json")
    pool = np.array(ids["pool"])
    linear = [
        q
        for name in ("masked", "repriced", "marked")
        for q in read(a.root / (name + ".json"))
    ]
    for f in a.extra:
        linear.extend(read(f))
    A, B = matrix(linear)
    status = (A @ X.T >= B[:, None]).all(axis=0)
    chosen = pool[status[pool]]
    keys = set(weights(a.previous / "issued/proof.txt").values())
    errors = np.zeros(len(X), bool)
    for k, b in keys:
        errors |= X[:, k].sum(1) < b
    focus = np.setdiff1d(chosen[~errors[chosen]], ids["test"])
    broad = sorted(np.flatnonzero(~errors & status).tolist())
    if a.final:
        audit = read(a.final)["higher"]
        focus = np.intersect1d(focus, audit["hard_after_growth"])
        broad = audit["after_growth"]
        for transfer in a.transfer:
            winners = set()
            for group in read(transfer)["hits"]:
                winners.update(map(int, group))
            focus = np.setdiff1d(focus, sorted(winners))
            broad = sorted(set(broad) - winners)
    print("failed supports", int(errors.sum()), "eligible", len(focus), flush=True)
    records = {}
    for rec in read(a.anchors):
        v = np.asarray(rec["absolute"]) - t[:, 1]
        require(v.shape == (667,) and v.sum() + 375 == rec["score"], "anchor")
        E = np.maximum(X - v, 0).sum(axis=1)
        vals = E[focus]
        nearest = focus[vals == vals.min()]
        row = {
            "score": rec["score"],
            "minimum": int(vals.min()),
            "ids": nearest.tolist(),
            "counts": np.bincount(vals).tolist(),
        }
        row["broad_minimum"] = int(E[broad].min())
        row["broad_ids"] = np.intersect1d(
            broad, np.flatnonzero(E == row["broad_minimum"])
        ).tolist()
        records[rec["name"]] = row
        print(
            rec["name"],
            rec["score"],
            row["minimum"],
            len(nearest),
            nearest[:5],
            flush=True,
        )
    a.out.write_bytes(
        encode(
            {
                "anchors": sha(a.anchors.read_bytes()),
                "records": records,
                "eligible": focus.tolist(),
                "broad": broad,
                "unsupported": np.flatnonzero(errors).tolist(),
            }
        )
    )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("previous", "root", "table", "anchors", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("extra", nargs="*", type=Path)
    cli.add_argument("--final", type=Path)
    cli.add_argument("--transfer", type=Path, nargs="*", default=[])
    run(cli.parse_args())
