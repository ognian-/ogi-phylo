"""Price path packings against integer challengers, leaves and an unrestricted LP."""

from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from construct_records_bank import Bank
from futures_branch_roster import read_layer
from horizons_branch_roster import domain
from repairs_branch import solve
from scipy import sparse
from stitches_branch import output, panel, read
from turns_branch import load


def matrix(claims, n=667):
    idx = []
    val = []
    offset = [0]
    rhs = []
    for row in claims:
        used = set()
        for j, c in row["terms"]:
            require(
                type(c) is int
                and type(j) is int
                and 0 <= j < 667
                and j not in used
                and 0 < c < 10000,
                "coefficient",
            )
            used.add(j)
            idx.append(j)
            val.append(c)
        require(type(row["rhs"]) is int and 0 < row["rhs"] < 10**6, "rhs")
        rhs.append(row["rhs"])
        offset.append(len(idx))
    return sparse.csr_matrix(
        (np.array(val, np.int64), idx, offset), shape=(len(rhs), n)
    ), np.asarray(rhs, np.int64)


def witnesses(old, futures, out):
    oldids = read(futures / "branch/grade.json")["d3"]
    early = read_layer(futures / "branch", "d3")[oldids]
    fourth = panel([old / "live.points"])
    remaining = domain(old)
    X = np.vstack([early, fourth, remaining])[:, :667]
    output(out / "exception", fourth[-1:])
    ids = read(out / "roster.json")
    cohorts = {
        "E3": X[:3],
        "E4": X[3:61],
        "paths_remaining": fourth[ids["live"], :667],
        "broad": X[61:],
        "without_old_hits": X[61:][ids["pool"]],
        "late": X[61:][ids["late"]],
        "test": X[61:][ids["test"]],
    }
    return cohorts


def run(a):
    old = a.old
    root = a.out.parent
    cohorts = witnesses(old, a.futures, root)
    b, d = load(old / "more")
    cohorts.update(
        root=np.atleast_2d(d["x"][:667]),
        split=np.load(a.futures / "split/joined.npz")["x"],
        historical_search=np.load(old / "fresh.npz")["x"],
    )
    if a.trajectory:
        cohorts["new_search"] = np.load(a.trajectory)["x"]
    stats = {}
    for file in a.menus:
        claims = read(file)
        A, B = matrix(claims)
        rows = {}
        for name, x in cohorts.items():
            miss = B[:, None] - A @ x.T
            rows[name] = {
                "cases": len(x),
                "excluded": int((miss > 1e-6).any(axis=0).sum()),
                "hits": int((miss > 1e-6).sum()),
                "tight": int((abs(miss) < 1e-6).sum()),
                "best": float(miss.max()),
            }
        stats[file.name] = {
            "sha": sha(file.read_bytes()),
            "claims": len(claims),
            "stats": rows,
        }
        print(file.name, rows, flush=True)
    if a.refit:
        added = read(a.refit)
        A, B = matrix(added, b.columns)
        ext = Bank(
            b.sites,
            b.base,
            sparse.vstack([b.rows, A], format="csr"),
            np.r_[b.rhs, B],
            {},
        )
        objective, paid = solve(ext, d, a.out)
        stats["refit"] = {
            "bank_rows": len(ext.rhs),
            "objective": objective,
            "paid": len(paid),
            "new_paid": int((paid >= len(b.rhs)).sum()),
            "source": sha(a.refit.read_bytes()),
        }
    a.out.with_suffix(".json").write_bytes(encode(stats))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("old", "futures", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("menus", nargs="+", type=Path)
    cli.add_argument("--refit", type=Path)
    cli.add_argument("--trajectory", type=Path)
    run(cli.parse_args())
