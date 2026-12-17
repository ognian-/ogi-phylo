"""Recover the exact Cartesian product of 628 repairs of the last 24 points."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import encode, require
from construct_records_bank import decode


def study(root):
    triples = json.loads((root / "charged.json").read_bytes())
    pts = decode((root / "final.points").read_bytes(), b"POINTS2")
    require(len(pts) == 24 and len(triples) == 884, "study dimensions")
    A = np.stack(
        [
            np.bincount([v for s in group for v in s], minlength=667)
            for group, costs, r in triples
        ]
    )
    B = np.asarray([sum(costs) + r for group, costs, r in triples])
    deficits = B[:, None] - A @ pts[:, :667].T
    # The origins already satisfy every preceding inequality. Their site
    # coefficients are nonnegative, so only these 884 rows can eliminate
    # a one-unit repair. Compare across origins before deduplication.
    repair = (A[:, None, :] >= deficits[:, :, None]).all(axis=0)
    right = np.flatnonzero(repair.all(axis=0))
    require(
        len(right) == 45 and np.array_equal(repair.any(axis=0), repair.all(axis=0)),
        "Cartesian family",
    )
    expected = set()
    for p in pts:
        for j in right:
            x = p[:667].copy()
            x[j] += 1
            expected.add(x.tobytes())
    records = json.loads((root / "next.json").read_bytes())
    lookup = {}
    for path, _ in records["panels"]:
        for k, q in enumerate(decode((root / path).read_bytes(), b"POINTS2")):
            lookup[q[:667].tobytes()] = (path, k)
    require(len(expected) == 1038 and expected <= lookup.keys(), "repair family")
    result = {
        "origins": "final.points",
        "sites_zero_based": right.tolist(),
        "hit_counts": (deficits > 0).sum(axis=0).tolist(),
        "products": int(repair.sum()),
        "distinct": len(expected),
        "members": [lookup[x] for x in sorted(expected)],
    }
    print(len(pts), len(right), int(repair.sum()), len(expected))
    (root / "family.json").write_bytes(encode(result))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    study(**vars(cli.parse_args()))
