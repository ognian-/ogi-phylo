"""Measure packings on matched assignments, retaining overlaps and support roles."""

from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from horizons_branch_price import matrix
from horizons_branch_roster import domain
from stitches_branch import panel, read


def run(a):
    rows = []
    spans = {}
    files = []
    for tag in ("masked", "repriced", "marked"):
        path = a.root / (tag + ".json")
        files.append(sha(path.read_bytes()))
        k = len(rows)
        rows += read(path)
        spans[tag] = list(range(k, len(rows)))
    A, B = matrix(rows)
    D = domain(a.previous)
    h = a.root
    old = read(h / "roster.json")
    cohorts = {
        "E4": panel([a.previous / "live.points"]),
        "higher": D,
        "hard": D[old["pool"]],
        "late": D[old["late"]],
        "test": D[old["test"]],
        "unrestricted": panel([h / "search.points"]),
        "exception_trial": panel([h / "hot.point"]),
    }
    x = np.load(h / "strong.npz")["x"][:667]
    require(np.max(B - A @ x) <= 1e-6, "new root cuts")
    prior = np.load(a.previous / "more.npz")["x"][:667]
    stats = {
        "digests": files,
        "root_violations": int((B - A @ prior > 1e-6).sum()),
        "root_612_margin": (B - A @ x)[spans["marked"]].tolist(),
    }
    joint = np.flatnonzero(
        (A[:, 542].toarray().ravel() > 0) & (A[:, 611].toarray().ravel() > 0)
    )
    stats["both"] = joint.tolist()
    for name, p in cohorts.items():
        misses = A @ p[:, :667].T < B[:, None]
        live = ~misses.any(axis=0)
        others = misses.copy()
        others[joint] = False
        masks = misses[spans["masked"]].any(axis=0)
        paid = misses[spans["repriced"]].any(axis=0)
        target = misses[spans["marked"]].any(axis=0)
        row = {key: int(misses[ids].any(axis=0).sum()) for key, ids in spans.items()}
        row.update(
            cases=len(p),
            rejected=int((~live).sum()),
            marked_increment=int((target & ~(masks | paid)).sum()),
            joint=int(misses[joint].any(axis=0).sum()),
            joint_unique=int(((~live) & ~others.any(axis=0)).sum()),
        )
        if name == "E4":
            require(np.flatnonzero(live).tolist() == old["live"], "new E4 shortlist")
        stats[name] = row
        print(name, row)
    a.out.write_bytes(encode(stats))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("previous", "root", "out"):
        cli.add_argument(k, type=Path)
    run(cli.parse_args())
