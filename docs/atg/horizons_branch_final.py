"""Audit restored projection operands and path rows before the final blind search."""

from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from construct_records_bank import Bank
from horizons_branch_exact import D
from horizons_branch_mask import weights
from horizons_branch_price import matrix
from horizons_branch_roster import domain
from repairs_branch import solve
from scipy import sparse
from stitches_branch import panel, read
from turns_branch import load


def run(a):
    parent = a.old / "issued"
    keys = sorted(set(weights(parent / "proof.txt").values()))
    W, U = matrix([{"terms": [[j, 1] for j in k], "rhs": v} for k, v in keys], 1441)
    h = a.root
    files = [
        h / "masked.json",
        h / "repriced.json",
        h / "marked.json",
        a.paths / "bonus.json",
        a.paths / "bonus5.json",
    ]
    claims = [row for f in files for row in read(f)]
    A, B = matrix(claims, 1441)
    require(len(B) == 92, "full roster")
    exact = read(h / "exact.json")
    for key in ("more", "strong"):
        x = np.array(exact[key]["x"], np.int64)
        print(
            key,
            "minimum W, A slack",
            int((W @ x - D * U).min()),
            int((A @ x - D * B).min()),
        )
        require(
            (W @ x >= D * U).all() and (key != "strong" or (A @ x >= D * B).all()),
            "stale bracket",
        )
    info = {"weights": len(U), "digests": [sha(f.read_bytes()) for f in files]}
    old = read(h / "roster.json")
    x = domain(a.old)
    trial = read(a.growth)
    blocked = set(trial["unpaid"])
    for group in trial["hits"]:
        blocked.update(map(int, group))
    for label, rows in [
        ("higher", x),
        ("E4", panel([a.old / "live.points"])),
        ("search", panel([h / "search.points"])),
    ]:
        failed = A @ rows.T < B[:, None]
        missed = (W @ rows.T < U[:, None]).any(axis=0)
        joint = np.flatnonzero(
            (A[:, 542].toarray().ravel() > 0) & (A[:, 611].toarray().ravel() > 0)
        )
        other = failed.copy()
        other[joint] = False
        live = ~failed.any(axis=0) & ~missed
        summary = {
            "unpaid": np.flatnonzero(missed).tolist(),
            "left": np.flatnonzero(live).tolist(),
            "by_stage": {
                str(k): int(failed[:k].any(axis=0).sum()) for k in (47, 68, 81, 92)
            },
            "joint": int(failed[joint].any(axis=0).sum()),
            "joint_unique": int((failed.any(axis=0) & ~other.any(axis=0)).sum()),
        }
        if label == "higher":
            require(summary["unpaid"] == trial["unpaid"], "operands")
            summary["after_growth"] = sorted(set(summary["left"]) - blocked)
            summary["hard_after_growth"] = sorted(
                set(summary["after_growth"]) & set(old["pool"])
            )
            for k in ("pool", "test", "late"):
                summary[k] = int(failed[:, old[k]].any(axis=0).sum())
        print(
            label,
            {
                k: len(v) if type(v) is list and label == "higher" else v
                for k, v in summary.items()
            },
        )
        info[label] = summary
    h.joinpath("final.info").write_bytes(encode(info))
    if a.refit:
        b, d = load(a.old / "more")
        ext = Bank(
            b.sites,
            b.base,
            sparse.vstack([b.rows, W, A], format="csr"),
            np.r_[b.rhs, U, B],
            {},
        )
        objective, paid = solve(ext, d, h / "final")
        print(
            "full",
            len(ext.rhs),
            objective,
            "new paid",
            (paid[paid >= len(b.rhs)] - len(b.rhs)).tolist(),
        )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("old", "root", "paths", "growth"):
        cli.add_argument(k, type=Path)
    cli.add_argument("--refit", action="store_true")
    run(cli.parse_args())
